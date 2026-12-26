#include "money/money.hpp"

using namespace ol;

namespace {

int32_t account;
int32_t amount;

constexpr const char *accountNames[] = {"Cash", "Bank", nullptr};
constexpr const char *amountNames[] = {"$1,000", "$10,000", "$100,000", "$500,000", "$1,000,000", nullptr};
constexpr int64_t amounts[] = {1'000, 10'000, 100'000, 500'000, 1'000'000};

/* The game takes a limited amount at once, so a large one goes in parts. */
int64_t rest;
Account target;
Task adding;

void addPart() {
    const Player player = Player::current();
    const int64_t most = player.mostToAdd(target);
    const int64_t part = rest < most ? rest : most;
    if (part <= 0 || !player.addMoney(part, target)) {
        showHelp("The game takes no more money there.");
        adding.cancel();
        return;
    }
    rest -= part;
    if (rest <= 0) {
        adding.cancel();
    }
}

void add() {
    if (adding) {
        showHelp("Still adding the last amount.");
        return;
    }
    rest = amounts[amount];
    target = static_cast<Account>(account);
    adding = Scheduler::every({.frames = 10}, addPart);
}

void take() {
    const Player player = Player::current();
    const auto from = static_cast<Account>(account);
    const int64_t have = player.money(from);
    const int64_t wanted = amounts[amount] < have ? amounts[amount] : have;
    if (wanted > 0 && !player.takeMoney(wanted, from)) {
        showHelp("The game refused it.");
    }
}

template <Account from> void write(TextWriter &out) {
    out.append("$", Player::current().money(from));
}

constexpr Setting settings[] = {
    {"money_account", account, accountNames, 0},
    {"money_amount", amount, amountNames, 2},
};

constexpr Item items[] = {
    Info("Cash", write<Account::Cash>).icon(icons::moneyBox).needs(needs<Player::moneyNeeds>),
    Info("Bank", write<Account::Bank>).needs(needs<Player::moneyNeeds>),
    Section("Change"),
    Choice("Account", account, accountNames).about("The bank holds at most $2,000,000."),
    Choice("Amount", amount, amountNames),
    Action("Add", add).icon(icons::plus).needs(needs<Player::moneyNeeds>),
    Action("Take away", take).needs(needs<Player::moneyNeeds>),
};

} // namespace

const Feature moneyFeature = {.settings = settings};

const Page moneyPage = {.title = "Money", .items = items};
