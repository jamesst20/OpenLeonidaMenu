#include "check.hpp"
#include "fake_car.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "vehicle/control_abi.hpp"

#include "ol/ol.hpp"

#include <vector>

using namespace ol;

namespace {

using Breath = test::Recorded<menu::natives::pedMaxBreath>;
using StartEngine = test::Recorded<natives::vehicleStartEngine>;
using HasNitrous = test::Recorded<menu::natives::vehicleHasNitrous>;
using SetNitrous = test::Recorded<menu::natives::vehicleSetNitrous>;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;

constexpr int32_t longerThanItLasts = 600; /* frames */

struct Water {
    uint8_t unknown1[0x10];
    uint8_t flags;
    uint8_t unknown2[0x33];
    float depth;
};

struct Engine {
    uint8_t unknown1[0xed];
    uint8_t isBroken;
    uint8_t unknown2[0x32];
};

struct Damage {
    uint32_t count;
    alignas(4) uint8_t engines[8]; /* a pointer */
};

Water water;
Engine engine;
Damage damage;
std::vector<uint32_t> cleared;

uintptr_t riders(uint32_t /*number*/) {
    return 1;
}

void openDriving() {
    test::start();
    FakeCar::use({}, {});
    Breath::use();
    StartEngine::use();
    cleared.clear();
    water = {.unknown1 = {}, .flags = 5, .unknown2 = {}, .depth = 0.0F};
    engine.isBroken = 1;
    const Engine *first = &engine;
    damage.count = 1;
    std::memcpy(damage.engines, &first, sizeof first);
    test::put(addresses::vehicleRiders, riders);
    test::put(menu::addresses::entityWater, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&water); });
    test::put(menu::addresses::vehicleSeal, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&damage); });
    test::put(
        menu::addresses::vehicleSetStopped, +[](uintptr_t /*riders*/, menu::abi::Stopped reason, bool on) {
            CHECK(!on);
            cleared.push_back(static_cast<uint32_t>(reason));
        });
    test::put(menu::values::vehicleEngines, 0);
    test::put(menu::values::engineBroken, offsetof(Engine, isBroken));
    test::putRest(needs<Vehicle::engineNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Boost, jump & fly"));
}

/* In a vehicle with a tank of its own. */
void openBoost() {
    openDriving();
    HasNitrous::use();
    SetNitrous::use();
    SetVelocity::use();
    test::putRest(needs<Entity::velocityNeeds>);
    HasNitrous::result = 1;
}

void holdBoost(int32_t frames) {
    for (int32_t i = 0; i < frames; i++) {
        test::frame(buttons::l3);
    }
}

} // namespace

TEST(infiniteNitroOnlyFillsTheTankOfTheVehicle) {
    openBoost();
    HasNitrous::result = 0;
    CHECK(rows::choose("Infinite nitro"));
    holdBoost(3);
    CHECK_EQUAL(SetNitrous::count, 0); /* it has no tank */
    HasNitrous::result = 1;
    holdBoost(3);
    CHECK_EQUAL(SetNitrous::count, 3);
    CHECK_EQUAL(SetNitrous::args[2].f, 1.0F);
    CHECK_EQUAL(SetVelocity::count, 0); /* the game makes it faster, and nothing else does */
}

TEST(extraBoostLeavesTheTankAloneAndRunsOut) {
    openBoost();
    CHECK(rows::choose("Extra boost"));
    test::frames(3);
    CHECK_EQUAL(SetVelocity::count, 0);
    holdBoost(1);
    CHECK_EQUAL(SetVelocity::count, 1);
    holdBoost(longerThanItLasts);
    const int32_t before = SetVelocity::count;
    holdBoost(1);
    CHECK_EQUAL(SetVelocity::count, before);
    CHECK_EQUAL(SetNitrous::count, 0);
}

TEST(endlessExtraBoostDoesNotRunOut) {
    openBoost();
    CHECK(rows::choose("Extra boost"));
    CHECK(rows::choose("Endless extra boost"));
    holdBoost(longerThanItLasts);
    CHECK_EQUAL(SetVelocity::count, longerThanItLasts);
    CHECK(rows::choose("Extra boost"));
    holdBoost(1);
    CHECK_EQUAL(SetVelocity::count, longerThanItLasts); /* it does nothing alone */
}

TEST(boostSettingsFromBeforeStillWork) {
    test::start("nitro=1\nendless_nitro=1\n");
    test::openMenu();
    CHECK(rows::select("Extra boost"));
    CHECK(rows::select("Endless extra boost")); /* only there while the one above is on */
    test::press(test::openCombo);
    CHECK(test::game.saved.find("\nnitro=1\n") != std::string::npos);
    CHECK(test::game.saved.find("endless_nitro=1\n") != std::string::npos);
}

TEST(extraBoostKeepsTheHotkeyFromItsEarlierName) {
    test::start("hotkey_r1_right=vehicles/boost_jump_fly/nitro\n");
    test::putRest(needs<Entity::velocityNeeds>);
    test::frame();
    test::press(buttons::r3 | buttons::r1 | buttons::padRight);
    CHECK_EQUAL(test::game.message, "Extra boost: On");
}

TEST(drivesOnTheSeaFloorOnlyWhileItIsDeep) {
    openDriving();
    CHECK(rows::choose("Drive under water"));
    test::frame();
    CHECK(cleared.empty());
    CHECK_EQUAL(Breath::count, 0);
    CHECK_EQUAL(water.flags, 5);

    water.depth = 1.0F;
    test::frame();
    CHECK_EQUAL(water.flags, 4);
    CHECK_EQUAL(engine.isBroken, 0);
    CHECK_EQUAL(cleared.size(), 2U);
    CHECK_EQUAL(cleared.back(), 5U);
    CHECK(StartEngine::count > 0);
    CHECK_EQUAL(Breath::args[2].f, 100000.0F);

    CHECK(rows::choose("Drive under water"));
    test::frame();
    CHECK_EQUAL(Breath::args[2].f, -1.0F);
}
