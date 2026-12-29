#include "check.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "recorded.hpp"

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

TEST(sinksToTheBottomAndWalksThere) {
    using Move = test::Recorded<natives::entityMove>;
    static float height;
    water = {.unknown1 = {}, .flags = 0, .unknown2 = {}, .depth = 1.0F};
    openFlight();
    Move::use();
    test::put(natives::rayResult, +[](NativeContext *context) { context->result[0].u = 2; }); /* nothing in the way */
    test::putRest(needs<Entity::moveNeeds>);
    test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = height; });
    test::put(menu::natives::pedSwimming, +[](NativeContext *context) { context->result[0].u = water.flags == 0; });
    test::put(menu::natives::pedMaxBreath, +[](NativeContext * /*context*/) {});
    height = 20.0F;
    CHECK(test::choose("Sink in water (infinite breath)"));
    test::frame();
    CHECK(Move::count > 0);
    CHECK_EQUAL(water.flags, 0);

    height = 1.0F;
    test::frames(2);
    CHECK_EQUAL(water.flags, Water::isIgnored);
    Move::count = 0;
    test::frames(5);
    CHECK_EQUAL(Move::count, 0);

    height = 10.0F; /* over an edge */
    test::frames(3);
    CHECK_EQUAL(water.flags, 0);
    CHECK(Move::count > 0);

    height = 1.0F;
    test::frames(2);
    CHECK(test::choose("Sink in water (infinite breath)"));
    test::frame();
    CHECK_EQUAL(water.flags, 0);
}

TEST(swimsAgainWhenTheMenuStartsAgain) {
    water = {.unknown1 = {}, .flags = 0x40, .unknown2 = {}, .depth = 0.0F};
    openFlight();
    test::frame();
    CHECK_EQUAL(water.flags, 0);
}
