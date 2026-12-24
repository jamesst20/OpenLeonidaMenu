#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "particles/particles.hpp"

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
    test::putRest(needs<nearbyNeeds, particleNeeds>);
    Loaded::result = 1;
    Health::result = 200;
    test::openMenu();
    CHECK(test::choose("World Menu"));
    CHECK(test::choose(page));
}

} // namespace

TEST(bleedsMoreWhenHurt) {
    openWorld("Chaos & Zombies");
    People::set(0, fake::kindField, EntityKind::Person);
    People::set(0, placeField, fake::playerPosition);
    test::frames(lookFrames);
    CHECK(test::select("Blood"));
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

TEST(letsMoneyRain) {
    constexpr int32_t rainFrames = 30;
    openWorld("Sky & Physics");
    CHECK(test::choose("Money rain (to look at)"));
    test::frames(rainFrames);
    CHECK(StartAt::count >= 2);
    CHECK(test::choose("Money rain (to look at)"));
    const int32_t before = StartAt::count;
    test::frames(rainFrames);
    CHECK_EQUAL(StartAt::count, before);
}
