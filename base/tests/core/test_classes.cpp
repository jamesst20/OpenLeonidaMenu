#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

/* Entity, Person, Player, Vehicle and Inventory. */

using namespace ol;

namespace {

using Health = test::Recorded<natives::entityHealth>;
using SetHealth = test::Recorded<natives::entitySetHealth>;
using MaxHealth = test::Recorded<natives::pedMaxHealth>;
using Invincible = test::Recorded<natives::entityInvincible>;
using DamageScale = test::Recorded<natives::pedDamageScale>;
using KeepSeat = test::Recorded<natives::pedKeepSeat>;
using VehicleOf = test::Recorded<natives::pedVehicle>;
using Entities = test::FakeEntities<4>;

constexpr size_t kindField = 0x30;
constexpr size_t numberField = 0x9c;
constexpr size_t originField = 0xe8;
constexpr uint32_t outInWorld = 4;
constexpr uint32_t noRequest = 7;

/* In the game's list. */
constexpr int32_t someone = 0;
constexpr int32_t car = 1;
constexpr int32_t crate = 2;

uintptr_t deleted;
uintptr_t deletedVehicle;

void start() {
    test::start();
    Health::use();
    SetHealth::use();
    MaxHealth::use();
    Invincible::use();
    DamageScale::use();
    KeepSeat::use();
    VehicleOf::use();
    Entities::use(EntityKind::Object);
    test::put(values::entityKind, kindField);
    test::put(values::entityId, numberField);
    test::put(values::entityOrigin, originField);
    test::put(addresses::entityDelete, +[](uintptr_t object) { deleted = object; });
    test::put(addresses::vehicleDelete, +[](uintptr_t object) { deletedVehicle = object; });
    test::put(addresses::noRequest, &noRequest);
    Entities::set(someone, kindField, EntityKind::Person);
    Entities::set(someone, originField, outInWorld);
    Entities::set(someone, numberField, 9U);
    Entities::set(car, kindField, EntityKind::Vehicle);
    Entities::set(crate, kindField, EntityKind::Object);
    deleted = 0;
    deletedVehicle = 0;
}

Person person() {
    return Entities::entity(someone).asPerson();
}

Vehicle vehicle() {
    return Entities::entity(car).asVehicle();
}

} // namespace

/* --- Entity ---------------------------------------------------------------------------------- */

TEST(removedThingsOfTheMapAreNotNearby) {
    static int32_t visited;
    start();
    const auto countNear = [] {
        visited = 0;
        eachNear(EntityKind::Object, 1000.0F, [](const Entity & /*entity*/) { visited++; });
        return visited;
    };
    CHECK_EQUAL(countNear(), 3);
    Entities::set(crate, fake::presenceField, uint8_t{0});
    CHECK_EQUAL(countNear(), 2);
}

TEST(anEntityKnowsWhatItIs) {
    start();
    CHECK(Entities::entity(crate).kind() == EntityKind::Object);
    CHECK(person() && vehicle());
    CHECK(!Entities::entity(car).asPerson());
    CHECK(!Entities::entity(someone).asVehicle());
    CHECK(person() != Entities::entity(car));

    const Entity gone({.lo = 0x500, .hi = 1});
    CHECK(!gone);
    CHECK(gone.kind() == EntityKind::None);
    CHECK(!Entity());
}

TEST(removesWhatIsInTheWorld) {
    start();
    CHECK(Entities::entity(crate).remove());
    CHECK_EQUAL(deleted, Entities::object(crate));
    CHECK(vehicle().remove());
    CHECK_EQUAL(deletedVehicle, Entities::object(car));
    CHECK(!Entity({.lo = 0x500, .hi = 1}).remove());

    deletedVehicle = 0;
    VehicleOf::result = Entities::handle(car).lo; /* the player is in it */
    CHECK(!vehicle().remove());
    CHECK_EQUAL(deletedVehicle, 0);
}

TEST(aPersonNeedsMoreToBeInvincible) {
    start();
    vehicle().setInvincible(true);
    CHECK_EQUAL(Invincible::args[2].u, 1);
    CHECK_EQUAL(KeepSeat::count, 0);

    person().setInvincible(true);
    CHECK_EQUAL(KeepSeat::args[2].u, 1);
    CHECK_EQUAL(DamageScale::count, 9);
    CHECK_EQUAL(DamageScale::args[3].f, 0.0F);
    person().setInvincible(false);
    CHECK_EQUAL(DamageScale::args[3].f, 1.0F);
}

/* --- Person ---------------------------------------------------------------------------------- */

TEST(healsAPerson) {
    start();
    MaxHealth::result = 250;
    person().heal();
    CHECK_EQUAL(SetHealth::args[2].i, 250);
}

TEST(killsOnlyWhoIsOutInTheWorld) {
    start();
    person().kill();
    CHECK_EQUAL(SetHealth::count, 0); /* already dead */

    Health::result = 100;
    person().setHealth(0);
    CHECK_EQUAL(SetHealth::count, 1);
    CHECK_EQUAL(SetHealth::args[2].i, 0);
    CHECK_EQUAL(Invincible::args[2].u, 0);

    Entities::set(someone, originField, 0U);
    person().kill();
    CHECK_EQUAL(SetHealth::count, 1);
}

TEST(tellsAnimalsFromPeople) {
    constexpr size_t archetypeField = 0x20;
    constexpr size_t speciesField = 0x40;
    constexpr uint32_t human = 0xf6a70676;
    constexpr uint32_t alligator = 0x43f8c23f;
    alignas(8) static uint8_t archetype[0x80];
    start();
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeSpecies, speciesField);
    Entities::set(someone, archetypeField, &archetype[0]);
    std::memcpy(archetype + speciesField, &human, sizeof human);
    CHECK(!person().isAnimal());
    std::memcpy(archetype + speciesField, &alligator, sizeof alligator);
    CHECK(person().isAnimal());
}

TEST(knowsWhoIsOutInTheWorld) {
    start();
    CHECK(person().isOut());
    Entities::set(someone, originField, 0U);
    CHECK(!person().isOut());
    CHECK(!Person().isOut());
}

TEST(revivesOnlyTheDead) {
    using Resurrect = test::Recorded<natives::pedResurrect>;
    start();
    Resurrect::use();
    MaxHealth::result = 200;
    Health::result = 10;
    person().revive();
    CHECK_EQUAL(Resurrect::count, 0);
    Health::result = 0;
    person().revive();
    CHECK_EQUAL(Resurrect::count, 1);
    CHECK_EQUAL(SetHealth::args[2].i, 200);
}

TEST(fillsEveryPlateOfArmour) {
    using MaxArmour = test::Recorded<natives::pedMaxArmour>;
    using SetArmour = test::Recorded<natives::pedSetArmour>;
    start();
    MaxArmour::use();
    SetArmour::use();
    CHECK(!person().refillArmour());
    CHECK_EQUAL(SetArmour::count, 0); /* wears none */
    MaxArmour::result = 0x42480000;   /* 50.0 */
    CHECK(person().refillArmour());
    CHECK_EQUAL(SetArmour::count, 6);
    CHECK_EQUAL(SetArmour::args[2].f, 50.0F);
    CHECK_EQUAL(SetArmour::args[3].i, 5);
}

TEST(aPassengerStaysInTheSeat) {
    using SetFlag = test::Recorded<natives::pedSetFlag>;
    using IntoVehicle = test::Recorded<natives::pedIntoVehicle>;
    start();
    SetFlag::use();
    IntoVehicle::use();
    Player::current().enter(vehicle(), seats::passenger);
    CHECK_EQUAL(SetFlag::args[3].u, 1);
    CHECK_EQUAL(IntoVehicle::args[2].u, Entities::handle(car).lo);
    Player::current().enter(vehicle());
    CHECK_EQUAL(SetFlag::args[3].u, 0);
    CHECK_EQUAL(IntoVehicle::args[4].i, seats::driver);
    Player::current().setStaysInSeat(true);
    CHECK_EQUAL(SetFlag::args[3].u, 1);
}

TEST(aPlayerOnFootStopsBeforeSittingOutsideAScript) {
    using Stop = test::Recorded<natives::pedStopTasks>;
    using IntoVehicle = test::Recorded<natives::pedIntoVehicle>;
    start();
    test::game.host.ticksOutsideScripts = true;
    Stop::use();
    IntoVehicle::use();
    Player::current().enter(vehicle());
    CHECK_EQUAL(Stop::count, 1);
    CHECK_EQUAL(IntoVehicle::count, 0);
    test::frames(2);
    CHECK_EQUAL(IntoVehicle::count, 1);
    CHECK_EQUAL(IntoVehicle::args[2].u, Entities::handle(car).lo);
    CHECK_EQUAL(IntoVehicle::args[4].i, seats::driver);
}

TEST(followsThePlayer) {
    using Crew = test::Recorded<natives::playerCrew>;
    using Join = test::Recorded<natives::pedJoinCrew>;
    start();
    Crew::use();
    Join::use();
    person().followPlayer();
    CHECK_EQUAL(Join::count, 0);
    Crew::result = 0x77;
    person().followPlayer();
    CHECK_EQUAL(Crew::args[0].u, fake::player.lo);
    CHECK_EQUAL(Join::args[2].u, 0x77);
}

TEST(followsThePlayerInTheCrewWithTheNumberZero) {
    using Join = test::Recorded<natives::pedJoinCrew>;
    static constexpr uint64_t kind = 0x5000000000000;
    start();
    Join::use();
    test::put(
        natives::playerCrew, +[](NativeContext *context) {
            context->result[0].u = 0;
            context->result[1].u = kind;
        });
    person().followPlayer();
    CHECK_EQUAL(Join::count, 1);
    CHECK_EQUAL(Join::args[2].u, 0);
    CHECK_EQUAL(Join::args[3].u, kind);
}

/* --- Player ---------------------------------------------------------------------------------- */

TEST(setsTheWantedLevel) {
    using Set = test::Recorded<natives::wantedSet>;
    using Clear = test::Recorded<natives::wantedClear>;
    using Max = test::Recorded<natives::wantedMax>;
    using Points = test::Recorded<natives::wantedPoints>;
    using SetMax = test::Recorded<natives::wantedSetMaxPoints>;
    start();
    Set::use();
    Clear::use();
    Max::use();
    Points::use();
    SetMax::use();
    Max::result = 5;
    Points::result = 900;
    Player::current().setWantedLevel(3);
    CHECK_EQUAL(Set::args[2].i, 3);
    CHECK_EQUAL(SetMax::count, 0);

    Max::result = 2; /* a story moment */
    Player::current().setWantedLevel(3);
    CHECK_EQUAL(Points::args[0].i, 4);
    CHECK_EQUAL(SetMax::args[0].i, 899);
    Player::current().setWantedLevel(9);
    CHECK_EQUAL(SetMax::args[0].i, 900);
    CHECK_EQUAL(Set::args[2].i, Player::mostStars);

    CHECK_EQUAL(Clear::count, 0);
    Player::current().setWantedLevel(0);
    CHECK_EQUAL(Clear::count, 1);
    CHECK_EQUAL(Set::args[2].i, 0);
}

/* --- Vehicle --------------------------------------------------------------------------------- */

TEST(repairsAVehicle) {
    using FixPart = test::Recorded<natives::vehicleFixPart>;
    using FixAll = test::Recorded<natives::vehicleFixAll>;
    using StartEngine = test::Recorded<natives::vehicleStartEngine>;
    start();
    FixPart::use();
    FixAll::use();
    StartEngine::use();
    vehicle().repair();
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK_EQUAL(FixPart::count, 8);
    CHECK_EQUAL(FixAll::count, 1);
    CHECK_EQUAL(StartEngine::count, 1);
}

/* --- Inventory ------------------------------------------------------------------------------- */

namespace {

InventoryData bag;
uintptr_t component[4]; /* the last one is the inventory */
uint32_t answer;

void startWithInventory() {
    start();
    component[3] = reinterpret_cast<uintptr_t>(&bag);
    test::put(
        addresses::inventoryOf,
        +[](uint32_t number) { return number == 9 ? reinterpret_cast<uintptr_t>(component) : uintptr_t{0}; });
    test::put(
        addresses::inventoryAmount, +[](const void *contents, ItemId /*item*/) {
            CHECK(contents == bag.contents);
            return 4;
        });
    test::put(
        addresses::inventoryGive, +[](uint32_t *request, const InventoryData *to, ItemId item, int64_t amount) {
            CHECK(to == &bag);
            CHECK(item == ItemId::Parachute);
            CHECK_EQUAL(amount, 1);
            *request = answer;
        });
}

} // namespace

TEST(givesAnItem) {
    startWithInventory();
    answer = 3;
    CHECK(person().inventory().giveItem(ItemId::Parachute));
    CHECK_EQUAL(person().inventory().amountOf(ItemId::Parachute), 4);
    answer = noRequest;
    CHECK(!person().inventory().giveItem(ItemId::Parachute));

    const Inventory none(Entities::entity(crate));
    CHECK(!none.giveItem(ItemId::Parachute));
    CHECK_EQUAL(none.amountOf(ItemId::Parachute), 0);
}

TEST(emptyHandsHoldNoWeapon) {
    static uint32_t held;
    startWithInventory();
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { std::memcpy(context->args[2].p, &held, sizeof held); });
    held = 0x63701876;
    CHECK(person().inventory().currentWeapon() == Weapon::Duke1922);
    held = 0xa2719263;
    CHECK(person().inventory().currentWeapon() == Weapon::None);
}
