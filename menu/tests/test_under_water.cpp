#include "check.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/water.hpp"
#include "ol/ol.hpp"
#include "self/self.hpp"

using namespace ol;

namespace {

Water water;

/* The sounds of the game's scripts, and a camera. */
namespace sounds {

using OpenSet = test::Recorded<menu::natives::soundSetOpen>;
using CloseSet = test::Recorded<menu::natives::soundSetClose>;
using Create = test::Recorded<menu::natives::soundCreate>;
using Start = test::Recorded<menu::natives::soundStart>;
using Stop = test::Recorded<menu::natives::soundStop>;
using Free = test::Recorded<menu::natives::soundFree>;

constexpr uint64_t set = 3;
constexpr uint64_t sound = 7;

bool isCameraUnderWater;
bool areKept; /* by the game, until another save loads */

void use() {
    OpenSet::use();
    CloseSet::use();
    Create::use();
    Start::use();
    Stop::use();
    Free::use();
    OpenSet::result = set;
    Create::result = sound;
    isCameraUnderWater = true;
    areKept = true;
    test::put(menu::natives::soundSetHas, +[](NativeContext *context) { context->result[0].u = areKept ? 1 : 0; });
    test::put(menu::addresses::cameraUnderWater, +[] { return isCameraUnderWater; });
    test::put(addresses::objectNumber, +[](uint32_t *number) { *number = 1; });
}

} // namespace sounds

void openFlight() {
    test::start();
    test::put(values::entityId, 0);
    test::put(menu::addresses::entityWater, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&water); });
    test::openMenu();
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Fly & walk anywhere"));
}

} // namespace

TEST(walksUnderWaterWhileItIsOn) {
    water = {.unknown1 = {}, .flags = 3, .unknown2 = {}, .depth = 1.0F};
    openFlight();
    CHECK(rows::choose("Walk under water"));
    test::frame();
    CHECK_EQUAL(water.flags, 0x43);
    water.flags = 0; /* as when the game wrote it at the same time */
    test::frame();
    CHECK_EQUAL(water.flags, 0x40);

    CHECK(rows::choose("Walk under water"));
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
    CHECK(rows::choose("Sink in water (infinite breath)"));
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
    CHECK(rows::choose("Sink in water (infinite breath)"));
    test::frame();
    CHECK_EQUAL(water.flags, 0);
}

TEST(swimsAgainWhenTheMenuStartsAgain) {
    water = {.unknown1 = {}, .flags = 0x40, .unknown2 = {}, .depth = 0.0F};
    openFlight();
    test::frame();
    CHECK_EQUAL(water.flags, 0);
}

TEST(hearsTheWaterWhileWalkingUnderIt) {
    water = {.unknown1 = {}, .flags = 3, .unknown2 = {}, .depth = 1.0F};
    openFlight();
    sounds::use();
    test::frames(2);
    CHECK_EQUAL(sounds::OpenSet::count, 0); /* the game plays it for one who swims */

    CHECK(rows::choose("Walk under water"));
    test::frames(5);
    CHECK_EQUAL(sounds::OpenSet::count, 1);
    CHECK_EQUAL(sounds::OpenSet::args[0].u, textKeyOf("underwater_sounds"));
    CHECK_EQUAL(sounds::Create::count, 1);
    CHECK_EQUAL(sounds::Create::args[0].u, sounds::set);
    CHECK_EQUAL(sounds::Start::count, 1);
    CHECK_EQUAL(sounds::Start::args[0].u, sounds::sound);
    CHECK_EQUAL(sounds::Stop::count, 0);

    sounds::isCameraUnderWater = false;
    test::frames(2);
    CHECK_EQUAL(sounds::Stop::count, 1);
    CHECK_EQUAL(sounds::Stop::args[0].u, sounds::sound);
    CHECK_EQUAL(sounds::Free::count, 1);
    CHECK_EQUAL(sounds::CloseSet::count, 1);

    sounds::isCameraUnderWater = true;
    test::frames(2);
    CHECK_EQUAL(sounds::Start::count, 2);
    CHECK(rows::choose("Walk under water"));
    test::frames(2);
    CHECK_EQUAL(sounds::Stop::count, 2);
    CHECK_EQUAL(sounds::Free::count, 2);
    CHECK_EQUAL(sounds::CloseSet::count, 2);
}

TEST(startsTheWaterAgainAfterTheGameDroppedIt) {
    openFlight();
    sounds::use();
    CHECK(rows::choose("Walk under water"));
    test::frames(2);
    sounds::areKept = false;
    test::frame();
    sounds::areKept = true;
    test::frames(3);
    CHECK_EQUAL(sounds::Start::count, 2);
    CHECK_EQUAL(sounds::Stop::count, 0); /* it may be somebody else's by now */
}

TEST(letsGoOfTheSetWhenTheGameHasNoRoomForASound) {
    openFlight();
    sounds::use();
    sounds::Create::result = ~uint64_t{0};
    CHECK(rows::choose("Walk under water"));
    test::frames(3);
    CHECK_EQUAL(sounds::Start::count, 0);
    CHECK(sounds::OpenSet::count > 0);
    CHECK_EQUAL(sounds::CloseSet::count, sounds::OpenSet::count);
}

TEST(endsTheWaterWhenAnotherBuildTakesOver) {
    openFlight();
    sounds::use();
    CHECK(rows::choose("Walk under water"));
    test::frames(2);
    CHECK(!flightFeature.stop());
    CHECK(rows::choose("Walk under water"));
    test::frames(2);
    CHECK_EQUAL(sounds::Stop::count, 1);
    CHECK(flightFeature.stop());
}
