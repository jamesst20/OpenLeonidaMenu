#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "particles/particles.hpp"
#include "world/blood.hpp"

#include "ol/ol.hpp"

/* Blood and money that are only to look at. */

using namespace ol;

namespace {

using Loaded = test::Recorded<natives::particlesLoaded>;
using Load = test::Recorded<natives::particlesLoad>;
using Start = test::Recorded<natives::particleStart>;
using StartAt = test::Recorded<natives::particleStartAt>;
using Health = test::Recorded<natives::entityHealth>;
using People = test::FakeEntities<2>;

constexpr size_t placeField = 0x70;
constexpr int32_t lookFrames = 8;

struct FakeBlood {
    float scale;
    uint8_t isLess[2];
};

FakeBlood wounds;
float sprayScale;

void useBlood(float scale) {
    wounds = {.scale = scale, .isLess = {}};
    sprayScale = scale;
    test::put(menu::addresses::bloodScale, &wounds);
    test::put(menu::addresses::bloodSprayScale, &sprayScale);
}

void openWorld(const char *page) {
    test::start();
    Loaded::use();
    Load::use();
    Start::use();
    StartAt::use();
    Health::use();
    People::use(EntityKind::Person);
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityPlace, placeField);
    useBlood(1.0F);
    test::putRest(needs<nearbyNeeds, particleNeeds, noBloodNeeds>);
    Loaded::result = 1;
    Health::result = 200;
    test::openMenu();
    CHECK(rows::choose("World"));
    CHECK(rows::choose(page));
}

} // namespace

TEST(bleedsMoreWhenHurt) {
    openWorld("Chaos");
    People::set(0, fake::kindField, EntityKind::Person);
    People::set(0, placeField, fake::playerPosition);
    test::frames(lookFrames);
    CHECK(rows::select("Blood"));
    test::press(buttons::padRight);
    test::frames(lookFrames);
    CHECK_EQUAL(Start::count, 0);
    Health::result = 150;
    test::frames(lookFrames);
    CHECK_EQUAL(Start::count, 1);
    test::press(buttons::padLeft);
    Health::result = 100;
    test::frames(lookFrames);
    CHECK_EQUAL(Start::count, 1);
}

TEST(takesAllBloodAwayAndGivesItBack) {
    constexpr float usual = 0.75F;
    using CleanBlood = test::Recorded<menu::natives::pedCleanBlood>;
    using CleanMarks = test::Recorded<menu::natives::pedCleanMarks>;
    using CleanGround = test::Recorded<menu::natives::groundCleanMarks>;
    openWorld("Chaos");
    useBlood(usual);
    CleanBlood::use();
    CleanMarks::use();
    CleanGround::use();
    test::Recorded<natives::pedMaxHealth>::use();
    test::Recorded<natives::pedMaxHealth>::result = 200;
    People::set(0, fake::kindField, EntityKind::Person);
    People::set(0, placeField, fake::playerPosition);
    test::frames(lookFrames);
    CHECK_EQUAL(wounds.scale, usual);
    CHECK(rows::select("Blood"));
    test::press(buttons::padLeft); /* around to the last one */
    CHECK(test::shows("None"));
    CHECK_EQUAL(wounds.isLess[0], 1);
    CHECK_EQUAL(wounds.isLess[1], 1);
    CHECK(sprayScale < usual);
    CleanBlood::count = 0;
    test::frames(30);
    CHECK_EQUAL(CleanBlood::count, 2); /* only the player */
    Health::result = 150;
    CleanBlood::count = 0;
    CleanGround::count = 0;
    test::frames(30);
    CHECK_EQUAL(CleanBlood::count, 4);
    CHECK(CleanMarks::count > 0);
    CHECK_EQUAL(CleanGround::count, 4);
    CHECK_EQUAL(Start::count, 0);

    test::press(buttons::padRight);
    CHECK_EQUAL(wounds.scale, usual);
    CHECK_EQUAL(wounds.isLess[0], 0);
    CHECK_EQUAL(sprayScale, usual);
}

TEST(givesBackTheBloodThatAnEarlierMenuTook) {
    test::start();
    useBlood(0.01F);
    test::putRest(needs<noBloodNeeds>);
    test::frame();
    CHECK_EQUAL(wounds.scale, 1.0F);
    CHECK_EQUAL(sprayScale, 1.0F);
}

TEST(letsMoneyRain) {
    constexpr int32_t rainFrames = 30;
    openWorld("Gravity & black hole");
    CHECK(rows::choose("Money rain (to look at)"));
    test::frames(rainFrames);
    CHECK(StartAt::count >= 2);
    CHECK(rows::choose("Money rain (to look at)"));
    const int32_t before = StartAt::count;
    test::frames(rainFrames);
    CHECK_EQUAL(StartAt::count, before);
}
