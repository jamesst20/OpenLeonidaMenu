#include "check.hpp"
#include "game.hpp"

#include "common/water.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

Water water;

void openFlight() {
    test::start();
    test::put(values::entityId, 0);
    test::put(menu::addresses::entityWater, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&water); });
    test::openMenu();
    CHECK(test::choose("Self Menu"));
    CHECK(test::choose("Abilities"));
    CHECK(test::choose("Walk on water / air, flight"));
}

} // namespace

TEST(walksUnderWaterWhileItIsOn) {
    water = {.unknown1 = {}, .flags = 3, .unknown2 = {}, .depth = 1.0F};
    openFlight();
    CHECK(test::choose("Walk under water"));
    test::frame();
    CHECK_EQUAL(water.flags, 0x43);
    water.flags = 0; /* as when the game wrote it at the same time */
    test::frame();
    CHECK_EQUAL(water.flags, 0x40);

    CHECK(test::choose("Walk under water"));
    test::frame();
    CHECK_EQUAL(water.flags, 0);
    water.flags = 0x41; /* the game's own wish is left alone */
    test::frame();
    CHECK_EQUAL(water.flags, 0x41);
}

TEST(swimsAgainWhenTheMenuStartsAgain) {
    water = {.unknown1 = {}, .flags = 0x40, .unknown2 = {}, .depth = 0.0F};
    openFlight();
    test::frame();
    CHECK_EQUAL(water.flags, 0);
}
