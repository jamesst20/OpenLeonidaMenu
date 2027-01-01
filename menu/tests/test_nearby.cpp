#include "check.hpp"
#include "common/door_abi.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "fake_pause_menu.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/arrow.hpp"
#include "common/fight.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>

/* What the menu does to the people and vehicles around the player. */

using namespace ol;

namespace {

using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using Spin = test::Recorded<natives::entitySpin>;
using Velocity = test::Recorded<natives::entityVelocity>;
using LastVehicle = test::Recorded<natives::lastVehicle>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Hold = test::Recorded<menu::natives::entityHold>;
using OpenDoor = test::Recorded<menu::natives::vehicleOpenDoor>;
using ShutDoor = test::Recorded<menu::natives::vehicleShutDoor>;
using Entities = test::FakeEntities<4>;

/* Who made an entity. */
constexpr uint32_t street = 5;
constexpr uint32_t mission = 7;

constexpr size_t kindField = 0x30;
constexpr size_t rightField = 0x40;
constexpr size_t forwardField = 0x50;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t numberField = 0x9c;
constexpr size_t originField = 0xe8;

EntityKind kind;
int32_t deleted[4];

struct Place {
    float x, y, z;
};

/* Metres to the east of the player. The game keeps positions within cells of 32 metres. */
void put(int32_t slot, float east, uint32_t origin) {
    struct Cell {
        int16_t x, y;
    };
    constexpr float cellSize = 32.0F;
    const float x = fake::playerPosition.x + east;
    const float y = fake::playerPosition.y;
    const Cell cell = {.x = static_cast<int16_t>(x / cellSize), .y = static_cast<int16_t>(y / cellSize)};
    const Place place = {.x = x - (cellSize * static_cast<float>(cell.x)),
                         .y = y - (cellSize * static_cast<float>(cell.y)),
                         .z = fake::playerPosition.z};
    Entities::set(slot, kindField, kind);
    Entities::set(slot, rightField, Place{.x = 1.0F, .y = 0.0F, .z = 0.0F});
    Entities::set(slot, forwardField, Place{.x = 0.0F, .y = 1.0F, .z = 0.0F});
    Entities::set(slot, placeField, place);
    Entities::set(slot, cellField, cell);
    Entities::set(slot, originField, origin << 18U);
}

void openPage(EntityKind around, const char *menu, const char *page) {
    test::start();
    SetVelocity::use();
    Spin::use();
    Velocity::use();
    LastVehicle::use();
    PedVehicle::use();
    Hold::use();
    OpenDoor::use();
    ShutDoor::use();
    kind = around;
    Entities::use(kind);
    std::ranges::fill(deleted, 0);
    test::put(
        addresses::vehicleDelete, +[](uintptr_t object) {
            for (int32_t slot = 0; slot < count(deleted); slot++) {
                deleted[slot] += Entities::object(slot) == object ? 1 : 0;
            }
        });
    test::put(values::entityKind, kindField);
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, forwardField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(values::entityOrigin, originField);
    test::openMenu();
    CHECK(rows::choose(menu));
    CHECK(rows::choose(page));
}

/* The player drives the first car. */
void drive() {
    put(0, 0.0F, street);
    PedVehicle::result = Entities::handle(0).lo;
}

/* Leans the first car to the left, by the sine and cosine of the angle. */
void lean(float sine, float cosine) {
    Entities::set(0, rightField, Place{.x = cosine, .y = 0.0F, .z = sine});
}

float rollWhileHoldingR1() {
    test::frame(buttons::r1);
    return Spin::argument<Vec3>(2).y;
}

} // namespace

TEST(clearsTheStreetButNotMissions) {
    openPage(EntityKind::Vehicle, "World", "Clear the area");
    put(0, 20.0F, street);
    put(1, 20.0F, mission);
    put(2, 90.0F, street);
    CHECK(rows::choose("Clear the area now"));
    test::frame();
    CHECK(deleted[0] > 0);
    CHECK_EQUAL(deleted[1], 0);
    CHECK_EQUAL(deleted[2], 0);
    CHECK_EQUAL(deleted[3], 0);
    test::frames(100);
}

TEST(pushesCarsAway) {
    openPage(EntityKind::Vehicle, "World", "Traffic & people");
    put(0, 10.0F, street);
    put(1, 100.0F, street);
    CHECK(rows::choose("Push vehicles away"));
    CHECK_EQUAL(SetVelocity::count, 1);
    CHECK_EQUAL(SetVelocity::args[0].u, Entities::handle(0).lo);
}

TEST(holdsTheTrafficAndLetsGo) {
    openPage(EntityKind::Vehicle, "World", "Traffic & people");
    put(0, 10.0F, street);
    CHECK(rows::choose("Freeze traffic"));
    test::frames(20);
    CHECK(Hold::count > 0);
    CHECK_EQUAL(Hold::args[2].u, 1);
    CHECK(rows::choose("Freeze traffic"));
    test::frames(20);
    CHECK_EQUAL(Hold::args[2].u, 0);
}

TEST(shutsTheDoorsOfParkedVehiclesAgainWhenSwitchedOff) {
    constexpr int32_t doors = 6;
    openPage(EntityKind::Vehicle, "World", "Traffic & people");
    put(0, 10.0F, street);
    CHECK(rows::choose("Open parked vehicles"));
    test::frames(20);
    CHECK(OpenDoor::count >= doors);
    CHECK_EQUAL(OpenDoor::args[0].u, Entities::handle(0).lo);
    CHECK_EQUAL(ShutDoor::count, 0);

    CHECK(rows::choose("Open parked vehicles"));
    test::frames(20);
    CHECK_EQUAL(ShutDoor::count, doors);
    CHECK_EQUAL(ShutDoor::args[0].u, Entities::handle(0).lo);
    const int32_t opened = OpenDoor::count;
    test::frames(20);
    CHECK_EQUAL(OpenDoor::count, opened);
    CHECK_EQUAL(ShutDoor::count, doors);
}

TEST(doesABackflip) {
    openPage(EntityKind::Vehicle, "Vehicles", "Handling & speed");
    CHECK(rows::select("Trick"));
    test::press(buttons::padRight);
    CHECK_EQUAL(Spin::count, 0);
    test::press(buttons::cross);
    CHECK_EQUAL(Spin::count, 0); /* on foot */

    drive();
    test::press(buttons::cross);
    CHECK_EQUAL(Spin::count, 1);
    const auto turn = Spin::argument<Vec3>(2);
    CHECK(turn.x > 3.0F); /* around its right side */
    CHECK_EQUAL(turn.y, 0.0F);
    CHECK_EQUAL(turn.z, 0.0F);
    test::press(buttons::padLeft);
}

TEST(staysOnTwoWheels) {
    constexpr int32_t steps = 3;
    openPage(EntityKind::Vehicle, "Vehicles", "Handling & speed");
    drive();
    CHECK(rows::select("Drive on two wheels"));
    for (int32_t i = 0; i < steps; i++) {
        test::press(buttons::padRight);
    }
    CHECK_EQUAL(Spin::count, 0);

    const float level = rollWhileHoldingR1();
    lean(0.4F, 0.917F);
    const float nearly = rollWhileHoldingR1();
    CHECK(level < nearly && nearly < 0.0F);
    lean(0.8F, 0.6F);
    CHECK(rollWhileHoldingR1() > 0.0F); /* back towards its wheels */

    lean(0.3F, -0.954F); /* on its roof */
    const int32_t before = Spin::count;
    test::frame(buttons::r1);
    CHECK_EQUAL(Spin::count, before);
    for (int32_t i = 0; i < steps; i++) {
        test::press(buttons::padLeft);
    }
}

TEST(staysOnTheOtherTwoWheels) {
    openPage(EntityKind::Vehicle, "Vehicles", "Handling & speed");
    drive();
    CHECK(rows::select("Drive on two wheels"));
    test::press(buttons::padLeft); /* the last one */
    const float level = rollWhileHoldingR1();
    lean(-0.4F, 0.917F);
    const float nearly = rollWhileHoldingR1();
    CHECK(level > nearly && nearly > 0.0F);
    lean(-0.8F, 0.6F);
    CHECK(rollWhileHoldingR1() < 0.0F);
    test::press(buttons::padRight);
}

TEST(slingsAVehicle) {
    constexpr int32_t enoughFrames = 60;
    openPage(EntityKind::Vehicle, "Vehicles", "Handling & speed");
    drive();
    CHECK(rows::select("Trick"));
    test::press(buttons::padLeft); /* the last one */
    test::press(buttons::cross);
    test::frame();
    CHECK(SetVelocity::argument<Vec3>(2).y < 0.0F); /* back first */
    test::frames(enoughFrames);
    CHECK(SetVelocity::argument<Vec3>(2).y > 40.0F);
    const int32_t before = SetVelocity::count;
    test::frames(enoughFrames);
    CHECK_EQUAL(SetVelocity::count, before);
    test::press(buttons::padRight);
}

TEST(limitsTheSpeed) {
    openPage(EntityKind::Vehicle, "Vehicles", "Handling & speed");
    drive();
    test::put(
        natives::entityVelocity, +[](NativeContext *context) {
            const Vec3 fast = {.y = 50.0F, .z = -1.0F};
            std::memcpy(context->result, &fast, sizeof fast);
        });
    CHECK(rows::select("Speed limiter"));
    test::press(buttons::padRight);
    test::frame();
    const auto limited = SetVelocity::argument<Vec3>(2);
    CHECK(limited.y > 2.77F && limited.y < 2.78F); /* 10 km/h */
    CHECK_EQUAL(limited.z, -1.0F);
    test::press(buttons::padLeft);
}

/* --- Friends --------------------------------------------------------------------------------- */

namespace {

constexpr uint32_t friends = 0x1111;
constexpr uint32_t enemies = 0x2222;
constexpr uint32_t groupOfPlayer = 0x6f0783f5;
constexpr int32_t enemySlot = 2;

/* What a group of people thinks of the others. */
struct Group {
    uint16_t index;
    uint8_t unknown[2];
    uint8_t opinions[12];
};

struct NamedGroup {
    uint64_t name;
    const Group *group;
};

struct GroupTable {
    const NamedGroup *groups;
    uint16_t count;
};

constexpr Group playerGroup = {.index = 2, .unknown = {}, .opinions = {}};
constexpr Group friendGroup = {.index = 0, .unknown = {}, .opinions = {0, 0, 1}};
constexpr Group enemyGroup = {.index = 0, .unknown = {}, .opinions = {0, 0, 5}};

} // namespace

TEST(protectsOnlyFriendsFromMissions) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    using KeepSeat = test::Recorded<natives::pedKeepSeat>;
    static constexpr NamedGroup groups[] = {
        {.name = groupOfPlayer, .group = &playerGroup},
        {.name = friends, .group = &friendGroup},
        {.name = enemies, .group = &enemyGroup},
    };
    static constexpr GroupTable table = {.groups = groups, .count = count(groups)};
    openPage(EntityKind::Person, "World", "Protect people");
    Invincible::use();
    KeepSeat::use();
    test::put(
        menu::natives::pedGroup, +[](NativeContext *context) {
            context->result[0].u = context->args[0].u == Entities::handle(enemySlot).lo ? enemies : friends;
        });
    test::put(menu::addresses::personGroups, &table);
    test::put(menu::values::groupIndex, offsetof(Group, index));
    test::put(menu::values::groupOpinions, offsetof(Group, opinions));
    put(0, 10.0F, mission);
    put(1, 10.0F, street);
    put(enemySlot, 10.0F, mission);
    CHECK(rows::choose("Partner & mission allies"));
    Invincible::use();
    test::frames(20);
    CHECK_EQUAL(Invincible::count, 1);
    CHECK_EQUAL(Invincible::args[0].u, Entities::handle(0).lo);
    CHECK_EQUAL(Invincible::args[2].u, 1);
    CHECK(rows::choose("Partner & mission allies"));
}

TEST(protectsThePeopleThatThePlayerPicks) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    using Health = test::Recorded<natives::entityHealth>;
    constexpr uint32_t outInWorld = 0x4;
    openPage(EntityKind::Person, "World", "Protect people");
    Invincible::use();
    Health::use();
    Health::result = 100;
    test::Recorded<natives::pedKeepSeat>::use();
    test::putRest(needs<arrowNeeds, friendNeeds>);
    put(0, 20.0F, street);
    put(1, 10.0F, street);
    for (int32_t slot = 0; slot < 2; slot++) {
        Entities::set(slot, originField, (street << 18U) | outInWorld);
    }
    CHECK(rows::choose("Pick people near me"));
    CHECK(rows::choose("Person (10 m)"));
    CHECK_EQUAL(Invincible::args[0].u, Entities::handle(1).lo);
    CHECK_EQUAL(Invincible::args[2].u, 1);
    Invincible::count = 0;
    test::frames(40); /* the game forgets it now and then */
    CHECK(Invincible::count >= 1);
    CHECK_EQUAL(Invincible::args[0].u, Entities::handle(1).lo);

    CHECK(rows::choose("Person (10 m)"));
    CHECK_EQUAL(Invincible::args[2].u, 0);
    Invincible::count = 0;
    test::frames(40);
    CHECK_EQUAL(Invincible::count, 0);
}

namespace {

constexpr int32_t guardOfBank = 0;
constexpr int32_t bodyguard = 1;
constexpr int32_t partner = 2;
constexpr int32_t passerby = 3;

/* A bank with a guard of its own, and the people of the player. */
void openBank() {
    openPage(EntityKind::Person, "World", "Clear the area");
    test::put(
        addresses::entityDelete, +[](uintptr_t object) {
            for (int32_t slot = 0; slot < count(deleted); slot++) {
                deleted[slot] += Entities::object(slot) == object ? 1 : 0;
            }
        });
    test::put(menu::addresses::personParts, +[](uint32_t /*number*/) { return uintptr_t{1}; });
    test::put(
        menu::natives::pedGroup, +[](NativeContext *context) {
            const bool isOurs = context->args[0].u == Entities::handle(bodyguard).lo;
            context->result[0].u = isOurs ? static_cast<uint32_t>(PersonGroup::Player) : 0;
        });
    test::put(
        menu::natives::partnerPed, +[](NativeContext *context) {
            memory::write<Handle>(reinterpret_cast<uintptr_t>(context->result), Entities::handle(partner));
        });
    put(guardOfBank, 5.0F, mission);
    put(bodyguard, 5.0F, mission);
    put(partner, 5.0F, mission);
    put(passerby, 5.0F, street);
}

void clearNow() {
    std::ranges::fill(deleted, 0);
    CHECK(rows::choose("Clear the area now"));
    test::frames(100);
}

} // namespace

TEST(clearsScriptedPeopleOnlyWhenAsked) {
    openBank();
    FakePauseMenu scripts;
    test::putRest(needs<scriptDataNeeds>);
    scripts.end();
    clearNow();
    CHECK(deleted[passerby] > 0);
    CHECK_EQUAL(deleted[guardOfBank], 0);

    CHECK(rows::choose("Include scripted people"));
    clearNow();
    CHECK(deleted[passerby] > 0);
    CHECK(deleted[guardOfBank] > 0);
    CHECK_EQUAL(deleted[bodyguard], 0);
    CHECK_EQUAL(deleted[partner], 0);

    CHECK(rows::choose("People"));
    CHECK(rows::choose("Animals"));
    clearNow();
    CHECK_EQUAL(deleted[guardOfBank], 0);
}

TEST(keepsScriptedPeopleInMissions) {
    openBank();
    FakePauseMenu scripts;
    test::putRest(needs<scriptDataNeeds>);
    scripts.offer(true, true, true, true);
    CHECK(rows::choose("Include scripted people"));
    clearNow();
    CHECK(deleted[passerby] > 0);
    CHECK_EQUAL(deleted[guardOfBank], 0);

    scripts.end();
    clearNow();
    CHECK(deleted[guardOfBank] > 0);
}

TEST(clearsObjectsButNotDoors) {
    static constexpr uint64_t doorSlot = 1;
    using MapName = menu::abi::MapName;
    openPage(EntityKind::Object, "World", "Clear the area");
    test::put(
        addresses::entityDelete, +[](uintptr_t object) {
            for (int32_t slot = 0; slot < count(deleted); slot++) {
                deleted[slot] += Entities::object(slot) == object ? 1 : 0;
            }
            memory::write<uint8_t>(object + fake::presenceField, 0); /* it stays in the list */
        });
    test::putRest(needs<Entity::removeNeeds>);
    test::put(menu::addresses::entityAttachment, +[](uint32_t /*number*/) { return uintptr_t{0}; });
    static int32_t handles;
    handles = 0;
    test::put(addresses::entityHandle, +[](uintptr_t /*object*/, Handle * /*out*/, int32_t /*mode*/) { handles++; });
    test::put(
        menu::addresses::objectMapName, +[](uintptr_t object) {
            const uint64_t slot = object == Entities::object(static_cast<int32_t>(doorSlot)) ? doorSlot : 0;
            return MapName{.halves = {slot, 0}};
        });
    test::put(menu::addresses::doorNumber, +[](const MapName *name) { return name->halves[0] + 1; });
    test::put(
        menu::addresses::doorFind,
        +[](uint64_t door) { return door == doorSlot + 1 ? uintptr_t{0x1000} : uintptr_t{0}; });
    put(0, 20.0F, 0);
    put(1, 20.0F, 0);
    put(2, 20.0F, mission);
    put(3, 90.0F, 0);
    CHECK(rows::choose("Clear the area now"));
    test::frame();
    CHECK_EQUAL(deleted[0], 0);
    CHECK(rows::choose("Objects"));
    CHECK(rows::choose("Clear the area now"));
    test::frames(3);
    CHECK_EQUAL(deleted[0], 1);
    CHECK_EQUAL(deleted[1], 0);
    CHECK_EQUAL(deleted[2], 0);
    CHECK_EQUAL(deleted[3], 0);
    CHECK_EQUAL(handles, 0); /* the game does not have enough of them for all objects of an area */
}

TEST(theBlackHolePullsObjectsThatNobodyHolds) {
    using Wake = test::Recorded<natives::entityWake>;
    static uint8_t attachment[0x150];
    attachment[0x14c] = 1;
    openPage(EntityKind::Object, "World", "Gravity & black hole");
    Wake::use();
    test::put(values::entityId, numberField);
    test::put(
        menu::addresses::entityAttachment,
        +[](uint32_t number) { return number == 1 ? reinterpret_cast<uintptr_t>(attachment) : 0; });
    test::putRest(needs<nearbyNeeds, Entity::velocityNeeds>);
    for (int32_t slot = 0; slot < 3; slot++) {
        put(slot, slot == 2 ? 90.0F : 20.0F, 0);
        Entities::set(slot, numberField, slot);
    }
    CHECK(rows::choose("Black hole"));
    CHECK(rows::select("Black hole pulls"));
    test::press(buttons::padLeft); /* objects */
    test::frames(20);
    CHECK(Wake::count > 0);
    CHECK_EQUAL(Wake::args[0].u, Entities::handle(0).lo);
    CHECK(SetVelocity::count > 0);

    CHECK(rows::choose("Black hole"));
    test::frame();
    Wake::count = 0;
    test::frames(20);
    CHECK_EQUAL(Wake::count, 0);
}
