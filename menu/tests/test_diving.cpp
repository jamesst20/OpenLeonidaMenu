#include "check.hpp"
#include "fake_car.hpp"
#include "recorded.hpp"
#include "vehicle/control_abi.hpp"

#include "ol/ol.hpp"

#include <vector>

using namespace ol;

namespace {

using Breath = test::Recorded<menu::natives::pedMaxBreath>;
using StartEngine = test::Recorded<natives::vehicleStartEngine>;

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
    CHECK(test::choose("Vehicle Menu"));
    CHECK(test::choose("Driving"));
}

} // namespace

TEST(drivesOnTheSeaFloorOnlyWhileItIsDeep) {
    openDriving();
    CHECK(test::choose("Drive under water"));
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

    CHECK(test::choose("Drive under water"));
    test::frame();
    CHECK_EQUAL(Breath::args[2].f, -1.0F);
}
