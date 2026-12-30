#include "check.hpp"
#include "core/money_abi.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>

/* How the menu adds money. The base tests how the game does it. */

using namespace ol;

namespace {

constexpr uint32_t acceptedRequest = 1;
constexpr uint32_t refusedRequest = 7;
constexpr uint32_t cashBalance = 0x96f2de61;
constexpr uint32_t cashItem = 0x64c35a35;

using Reward = detail::Reward;

int64_t cash;
int64_t bank;
int32_t adds;
bool refuses;

InventoryData bag;
const void *component[4] = {nullptr, nullptr, nullptr, &bag};

int64_t readBalance(const InventoryData * /*from*/, uint32_t /*kind*/, uint32_t account) {
    return account == cashBalance ? cash : bank;
}

void add(uint32_t *request, InventoryData * /*to*/, const detail::Deposit *what) {
    const Reward *reward = what->rewards;
    const auto amount = static_cast<int64_t>(reward->amount);
    adds++;
    *request = refuses ? refusedRequest : acceptedRequest;
    if (refuses) {
        return;
    }
    if (reward->item == cashItem) {
        cash += amount;
    } else {
        bank += amount * 2;
    }
}

void openStats() {
    test::start();
    cash = 500;
    bank = 100;
    adds = 0;
    refuses = false;
    test::put(addresses::inventoryOf, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(component); });
    test::put(addresses::noRequest, &refusedRequest);
    test::put(addresses::inventoryBalance, readBalance);
    test::put(addresses::moneyAdd, add);
    test::put(values::cashReward, 1);
    test::put(values::bankReward, 2);
    test::putRest(needs<Player::moneyNeeds>);
    test::openMenu();
    CHECK(rows::choose("Story & progress"));
}

/* Chooses the amount that many steps after the first, and starts over with that one. */
void addMoney(const char *row, int32_t steps, int32_t frames) {
    CHECK(rows::select(row));
    for (int32_t i = 0; i < steps; i++) {
        test::press(buttons::padRight);
    }
    test::press(buttons::cross);
    test::frames(frames);
    for (int32_t i = 0; i < steps; i++) {
        test::press(buttons::padLeft);
    }
}

} // namespace

TEST(addsLargeAmountsInParts) {
    openStats();
    addMoney("Add cash", 3, 400);
    CHECK_EQUAL(cash, 1'000'500);
    CHECK_EQUAL(adds, 10);
}

TEST(stopsAtAFullBank) {
    openStats();
    addMoney("Add to the bank", 4, 1000);
    CHECK_EQUAL(bank, 2'000'000);
}

TEST(stopsWhenTheGameRefuses) {
    openStats();
    refuses = true;
    addMoney("Add cash", 3, 200);
    CHECK_EQUAL(adds, 1);
}

TEST(givesBackWhatWasSpent) {
    openStats();
    CHECK(rows::choose("Lock cash"));
    test::frames(70);
    cash = 120;
    test::frames(130);
    CHECK_EQUAL(cash, 500);
    CHECK(rows::choose("Lock cash"));
    cash = 0;
    test::frames(130);
    CHECK_EQUAL(cash, 0);
}

/* --- Bags of cash ------------------------------------------------------------------------------ */

namespace {

using Entities = test::FakeEntities<2>;
using ModelLoaded = test::Recorded<natives::modelLoaded>;
using RayStart = test::Recorded<natives::rayStart>;

constexpr size_t archetypeField = 0x20;
constexpr size_t modelField = 0x60;
constexpr size_t placeField = 0x70;
constexpr size_t numberField = 0x9c;

alignas(8) uint8_t archetype[modelField + 8];
Vec3 bagPlace;
int32_t removals;
bool hasRoom;

int32_t createObject(uintptr_t /*queue*/, const detail::PropOptions *request, const void *, const void *, void *,
                     detail::PropUnusedOptions) {
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    std::memcpy(archetype + modelField, options + modelField, sizeof(uint64_t));
    Entities::set(1, archetypeField, static_cast<const uint8_t *>(archetype));
    Entities::set(1, numberField, 9U);
    std::array<float, 3> place = {};
    std::memcpy(&place, options + 0x40, sizeof place);
    Entities::set(1, placeField, place);
    return 0;
}

uintptr_t findObject(const Handle *entity) {
    if (entity->lo != Entities::handle(1).lo) {
        return fake::entityObject(entity);
    }
    return removals == 0 ? Entities::object(1) : 0;
}

void answerPosition(NativeContext *context) {
    const bool isBag = context->args[0].u == Entities::handle(1).lo;
    std::memcpy(context->result, isBag ? &bagPlace : &fake::playerPosition, sizeof bagPlace);
}

void answerRay(NativeContext *context) {
    constexpr int32_t ready = 2;
    *static_cast<int32_t *>(context->args[1].p) = hasRoom ? 0 : 1;
    context->result[0].i = ready;
}

void openStatsWithBags() {
    static const uint32_t objectQueue[8] = {0, 0, 0, 0, 0, 0, 0, 4};
    static const void *queuePointer = objectQueue;
    openStats();
    removals = 0;
    hasRoom = true;
    RayStart::use();
    RayStart::result = 1;
    test::put(natives::rayResult, answerRay);
    bagPlace = fake::playerPosition + Vec3{.y = 3.0F};
    ModelLoaded::use();
    ModelLoaded::result = 1;
    Entities::use(EntityKind::Object);
    test::put(addresses::entityObject, findObject);
    test::put(addresses::entityDelete, +[](uintptr_t /*object*/) { removals++; });
    test::put(addresses::objectCreate, createObject);
    test::put(addresses::objectNumber, +[](uint32_t *number) { *number = 1; });
    test::put(addresses::objectQueue, &queuePointer);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityId, numberField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, 0x7c);
    test::put(values::archetypeModel, modelField);
    test::put(natives::entityPosition, answerPosition);
    test::putRest(needs<propNeeds, Entity::removeNeeds, natives::entityKeep, Entity::moveNeeds>);
}

} // namespace

TEST(givesTheCashOfABagToWhoPicksItUp) {
    openStatsWithBags();
    addMoney("Drop a bag of cash", 1, 10);
    CHECK_EQUAL(cash, 500);
    CHECK_EQUAL(removals, 0);

    bagPlace = fake::playerPosition + Vec3{.y = 1.2F, .z = -1.0F};
    test::frames(60);
    CHECK_EQUAL(cash, 10'500);
    CHECK_EQUAL(removals, 1);
    test::frames(60);
    CHECK_EQUAL(cash, 10'500);
}

TEST(dropsNoBagIntoAWall) {
    openStatsWithBags();
    hasRoom = false;
    addMoney("Drop a bag of cash", 1, 10);
    CHECK(test::game.message.find("no room") != std::string::npos);
    bagPlace = fake::playerPosition;
    test::frames(60);
    CHECK_EQUAL(cash, 500);
}
