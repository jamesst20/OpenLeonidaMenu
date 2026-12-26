#include "check.hpp"
#include "core/money_abi.hpp"
#include "fake_natives.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>

/* The game's functions for money, and the memory they use. */

using namespace ol;

namespace {

constexpr uint32_t refusedRequest = 7;
constexpr uint32_t cashItem = 0x64c35a35;
constexpr uint32_t cashBalance = 0x96f2de61;

using Stack = detail::Stack;
using Plan = detail::Plan;

int64_t cash;
int64_t bank;
int32_t frees;
bool refuses;
bool needsMoreRoom;
bool hasCommitted;
int64_t taken;

InventoryData bag;
Stack heap[8];
int32_t transaction;
alignas(8) uint8_t component[0x20];
alignas(8) uint8_t catalog[0xc0];
const void *catalogPointer = catalog;
uint32_t catalogItems[2][8] = {{0x11}, {cashBalance}};

template <typename T> T fieldAt(const uint8_t *data, size_t place) {
    T value;
    std::memcpy(&value, data + place, sizeof value);
    return value;
}

template <typename T> void putAt(uint8_t *data, size_t place, const T &value) {
    std::memcpy(data + place, &value, sizeof value);
}

int64_t readBalance(const InventoryData *from, uint32_t /*kind*/, uint32_t account) {
    CHECK(from == &bag);
    return account == cashBalance ? cash : bank;
}

void add(uint32_t *request, InventoryData *to, const detail::Deposit *deposit) {
    const auto *what = reinterpret_cast<const uint8_t *>(deposit);
    const auto *reward = fieldAt<const uint8_t *>(what, 0x28);
    const auto amount = static_cast<int64_t>(fieldAt<float>(reward, 4));
    CHECK(to == &bag);
    *request = refuses ? refusedRequest : 1;
    if (refuses) {
        return;
    }
    if (fieldAt<uint32_t>(reward, 0) == cashItem) {
        cash += amount;
    } else {
        bank += amount * 2;
    }
}

bool makePlan(InventoryData * /*from*/, uint32_t /*kind*/, int64_t amount, Plan *out, const void *item,
              int32_t /*unknown*/) {
    CHECK(item == &catalogItems[1][2]);
    CHECK_EQUAL(out->capacity, 4);
    CHECK(out->stacks == out->first);
    if (needsMoreRoom) {
        out->stacks = heap;
    }
    out->stacks[0].amount = amount;
    out->stacks[0].used = 1;
    out->count = 1;
    return true;
}

void start() {
    test::start();
    cash = 500;
    bank = 100;
    frees = 0;
    refuses = false;
    needsMoreRoom = false;
    hasCommitted = false;
    putAt(fake::playerObject, 0x9c, 5U);
    putAt(component, 0x18, &bag);
    putAt(catalog, 0xb0, &catalogItems[0][0]);
    putAt(catalog, 0xb8, uint16_t{2});
    test::put(values::entityId, 0x9c);
    test::put(values::cashReward, 1);
    test::put(values::bankReward, 2);
    test::put(
        addresses::inventoryOf,
        +[](uint32_t number) { return number == 5 ? reinterpret_cast<uintptr_t>(component) : uintptr_t{0}; });
    test::put(addresses::noRequest, &refusedRequest);
    test::put(addresses::itemCatalog, &catalogPointer);
    test::put(addresses::inventoryBalance, readBalance);
    test::put(addresses::moneyAdd, add);
    test::put(addresses::moneyReward, component);
    test::put(addresses::moneyChange, component);
    test::put(addresses::moneyPlan, makePlan);
    test::put(
        addresses::moneyTransaction,
        +[](InventoryData *, int32_t, uint32_t, int32_t) -> void * { return &transaction; });
    test::put(
        addresses::moneyApply, +[](void *to, const detail::Withdrawal *withdrawal, int32_t) {
            const auto *what = reinterpret_cast<const uint8_t *>(withdrawal);
            CHECK(to == &transaction);
            taken = fieldAt<int64_t>(what, 0x28);
        });
    test::put(
        addresses::moneyCommit, +[](InventoryData *, void *what) {
            hasCommitted = what == &transaction;
            cash -= taken;
            return true;
        });
    test::put(addresses::moneyCancel, +[](void *) {});
    test::put(addresses::moneyDiscard, +[](void *) {});
    test::put(
        addresses::gameFree, +[](void *memory) {
            CHECK(memory == heap);
            frees++;
        });
}

} // namespace

TEST(addsMoneyToEachAccount) {
    start();
    CHECK(Player::current().addMoney(1000));
    CHECK_EQUAL(Player::current().money(), 1500);
    CHECK(Player::current().addMoney(1000, Account::Bank));
    CHECK_EQUAL(Player::current().money(Account::Bank), 1100);

    refuses = true;
    CHECK(!Player::current().addMoney(1000));
    CHECK_EQUAL(cash, 1500);
}

TEST(theBankCanBeAlmostFull) {
    start();
    CHECK_EQUAL(Player::current().mostToAdd(), 100'000);
    CHECK_EQUAL(Player::current().mostToAdd(Account::Bank), 300'000);
    bank = 1'999'000;
    CHECK_EQUAL(Player::current().mostToAdd(Account::Bank), 1000);
}

TEST(takesNoMoreThanThereIs) {
    start();
    CHECK(!Player::current().takeMoney(501));
    CHECK(!hasCommitted);
    CHECK(Player::current().takeMoney(500));
    CHECK(hasCommitted);
    CHECK_EQUAL(cash, 0);
    CHECK_EQUAL(frees, 0);
}

TEST(freesAListThatTheGameMoved) {
    start();
    needsMoreRoom = true;
    CHECK(Player::current().takeMoney(200));
    CHECK_EQUAL(cash, 300);
    CHECK_EQUAL(frees, 1);
}
