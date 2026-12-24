#include "core/request.hpp"
#include "ol/memory.hpp"
#include "ol/player.hpp"

/* Money is made of items in the inventory: some for the cash, and others for the bank. */

namespace ol {

namespace {

constexpr uint32_t moneyKind = 0x7c407083;
constexpr uint32_t rewarded = 0xbc9403c8;
constexpr uint32_t spent = 0x518e5c1c;
constexpr int64_t bankLimit = 2'000'000;

/* What the game calls an account, the item that fills it, and where that comes from. */
struct AccountInfo {
    uint32_t balance = 0;
    uint32_t reward = 0;
    uint32_t source = 0;
    ValueId dollars; /* for each item */
    int64_t mostAtOnce = 0;
};

constexpr AccountInfo cash = {
    .balance = 0x96f2de61,
    .reward = 0x64c35a35,
    .source = 0xe9458527,
    .dollars = values::cashReward,
    .mostAtOnce = 100'000,
};
constexpr AccountInfo bank = {
    .balance = 0x545aa73a,
    .reward = 0x5a4bcfc9,
    .source = 0x42b5aa6a,
    .dollars = values::bankReward,
    .mostAtOnce = 300'000,
};

const AccountInfo &infoOf(Account account) {
    return account == Account::Bank ? bank : cash;
}

struct Reward {
    uint32_t item;
    float amount;
    uint32_t unknown;
};

struct Deposit {
    uintptr_t type;
    uint64_t unknown1;
    uint64_t reason;
    uint64_t source;
    uint32_t count;
    uint32_t capacity;
    const Reward *rewards;
    uint64_t unknown2[2];
};

/* A stack of money in the inventory, and how much to take of it. */
struct Stack {
    uint64_t unknown1[2];
    uint64_t id[2];
    int64_t amount;
    uint64_t unknown2;
    uint32_t used;
    uint32_t unknown3;
};

/* What to take from which stacks. The game moves the list to its own memory when there are more than fit in here. */
struct Plan {
    static constexpr uint32_t room = 4;

    uint32_t capacity;
    uint32_t count;
    Stack *stacks;
    Stack first[room];
};

struct Withdrawal {
    uintptr_t type;
    uint64_t unknown;
    uint64_t reason;
    uint64_t id[2];
    int64_t amount;
    uint64_t kind;
};

struct CatalogItem {
    uint32_t id;
    uint8_t unknown[4];
    uint8_t definition[0x18];
};

static_assert(sizeof(Deposit) == 0x40, "deposits must match the game");
static_assert(sizeof(Stack) == 0x38, "stacks must match the game");
static_assert(offsetof(Plan, first) == 0x10, "plans must match the game");
static_assert(sizeof(Withdrawal) == 0x38, "withdrawals must match the game");
static_assert(sizeof(CatalogItem) == 0x20, "the item catalog must match the game");

using ReadBalance = int64_t(const InventoryData *from, uint32_t kind, uint32_t balance);
using AddMoney = void(uint32_t *request, InventoryData *to, const Deposit *what);
using MakePlan = bool(InventoryData *from, uint32_t kind, int64_t amount, Plan *out, const void *item, int32_t unknown);
using BeginTransaction = void *(InventoryData *from, int32_t unknown1, uint32_t reason, int32_t unknown2);
using ApplyWithdrawal = void(void *transaction, const Withdrawal *what, int32_t unknown);
using CommitTransaction = bool(InventoryData *from, void *transaction);
using EndTransaction = void(void *transaction);

/* The game's description of an item. */
const void *findDefinition(uint32_t id) {
    const uintptr_t catalog = memory::readPointer(addresses::itemCatalog.get());
    const auto *items = reinterpret_cast<const CatalogItem *>(memory::readPointer(catalog + 0xb0));
    const auto count = memory::read<uint16_t>(catalog + 0xb8);
    for (uint16_t i = 0; items && i < count; i++) {
        if (items[i].id == id) {
            return items[i].definition;
        }
    }
    return nullptr;
}

/* Takes what the plan says out of the inventory. */
bool carryOut(InventoryData *from, const Plan &plan) {
    static Withdrawal what;
    void *transaction = addresses::moneyTransaction.function<BeginTransaction>()(from, 0, spent, 0);
    if (!transaction) {
        return false;
    }
    int32_t changes = 0;
    for (uint32_t i = 0; i < plan.count; i++) {
        const Stack &stack = plan.stacks[i];
        if (stack.used != 0 && stack.amount > 0) {
            what = {
                .type = addresses::moneyChange.get(),
                .reason = spent,
                .id = {stack.id[0], stack.id[1]},
                .amount = stack.amount,
                .kind = moneyKind,
            };
            addresses::moneyApply.function<ApplyWithdrawal>()(transaction, &what, 0);
            changes++;
        }
    }
    if (changes > 0 && addresses::moneyCommit.function<CommitTransaction>()(from, transaction)) {
        return true;
    }
    addresses::moneyCancel.function<EndTransaction>()(transaction);
    addresses::moneyDiscard.function<EndTransaction>()(transaction);
    return false;
}

} // namespace

int64_t Player::money(Account account) const {
    auto *const read = addresses::inventoryBalance.function<ReadBalance>();
    const InventoryData *all = inventory().data();
    return read && all ? read(all, moneyKind, infoOf(account).balance) : 0;
}

int64_t Player::mostToAdd(Account account) const {
    const int64_t atOnce = infoOf(account).mostAtOnce;
    const int64_t room = account == Account::Bank ? bankLimit - money(account) : atOnce;
    return room < atOnce ? room : atOnce;
}

bool Player::addMoney(int64_t amount, Account account) const {
    static uint32_t request;
    static Reward reward;
    alignas(16) static Deposit deposit;
    const AccountInfo &info = infoOf(account);
    auto *const add = addresses::moneyAdd.function<AddMoney>();
    InventoryData *all = inventory().data();
    if (!areKnown(ol::needs<moneyNeeds>) || !add || !all || amount <= 0) {
        return false;
    }
    request = 0;
    const auto dollars = static_cast<int64_t>(info.dollars.get());
    const int64_t items = (amount + dollars - 1) / dollars;
    reward = {.item = info.reward, .amount = static_cast<float>(items)};
    deposit = {
        .type = addresses::moneyReward.get(),
        .reason = rewarded,
        .source = info.source,
        .count = 1,
        .capacity = 1,
        .rewards = &reward,
    };
    add(&request, all, &deposit);
    return isAccepted(request);
}

bool Player::takeMoney(int64_t amount, Account account) const {
    static Plan plan;
    auto *const makePlan = addresses::moneyPlan.function<MakePlan>();
    const void *definition = findDefinition(infoOf(account).balance);
    InventoryData *all = inventory().data();
    if (!areKnown(ol::needs<moneyNeeds>) || !definition || !all || amount <= 0 || money(account) < amount) {
        return false;
    }
    plan = {.capacity = Plan::room, .count = 0, .stacks = plan.first, .first = {}};
    const bool isDone = makePlan(all, moneyKind, amount, &plan, definition, 0) && carryOut(all, plan);
    if (plan.stacks && plan.stacks != plan.first) {
        addresses::gameFree.function<void(void *memory)>()(plan.stacks);
    }
    return isDone;
}

} // namespace ol
