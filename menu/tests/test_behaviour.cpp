#include "check.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include <cstring>

/* Things to do, faces and walks of the Animations Menu. */

using namespace ol;

namespace {

using Do = test::Recorded<menu::natives::pedDo>;
using Mood = test::Recorded<menu::natives::pedMood>;
using ClearMood = test::Recorded<menu::natives::pedClearMood>;
using WalkStyle = test::Recorded<menu::natives::pedWalkStyle>;
using Stance = test::Recorded<menu::natives::pedFightStance>;
using Stop = test::Recorded<natives::pedStopTasks>;
using Health = test::Recorded<natives::entityHealth>;

constexpr size_t originField = 0x100;

void openAnimations(const char *page) {
    test::start();
    Do::use();
    Mood::use();
    ClearMood::use();
    WalkStyle::use();
    Stance::use();
    Stop::use();
    Health::use();
    Health::result = 100;
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t)); /* out in the world */
    test::putRest(needs<nearbyNeeds>);
    test::openMenu();
    CHECK(rows::choose("Animations"));
    CHECK(rows::choose(page));
}

} // namespace

TEST(doesAThingUntilItIsStopped) {
    openAnimations("Things to do");
    CHECK(rows::choose("Sitting and lying (11)"));
    CHECK(rows::choose("Sit on the ground"));
    CHECK_EQUAL(Do::count, 1);
    CHECK_EQUAL(Do::args[2].u, textKeyOf("sit_ground"));
    CHECK_EQUAL(Do::args[3].i, -1);
    CHECK_EQUAL(Do::args[6].f, -1.0F);
    test::frames(200);
    CHECK_EQUAL(Do::count, 1);
    const int32_t stops = Stop::count;
    test::press(buttons::circle);
    CHECK(rows::choose("Stop"));
    CHECK_EQUAL(Stop::count, stops + 1);
}

TEST(keepsAFaceUntilItIsNormalAgain) {
    openAnimations("Face & walk");
    CHECK(rows::select("Face"));
    test::frames(300);
    CHECK_EQUAL(Mood::count + ClearMood::count, 0);
    test::press(buttons::padRight);
    CHECK_EQUAL(Mood::args[2].u, textKeyOf("default_angry"));
    CHECK_EQUAL(Mood::args[5].i, -1);
    const int32_t moods = Mood::count;
    test::frames(240);
    CHECK_EQUAL(Mood::count, moods + 2);
    test::press(buttons::padLeft);
    CHECK_EQUAL(ClearMood::count, 1);
    test::frames(240);
    CHECK_EQUAL(ClearMood::count, 1);
    CHECK_EQUAL(Mood::count, moods + 2);
}

TEST(walksNormallyAgain) {
    openAnimations("Face & walk");
    CHECK(rows::select("Walk"));
    test::press(buttons::padRight);
    CHECK_EQUAL(WalkStyle::args[2].u, 0xb4de951e);
    test::press(buttons::padLeft);
    CHECK_EQUAL(WalkStyle::args[2].u, 0);
    const int32_t walks = WalkStyle::count;
    CHECK(rows::choose("My bodyguards too"));
    test::frames(240);
    CHECK_EQUAL(WalkStyle::count, walks);
    CHECK(rows::choose("My bodyguards too"));
}

TEST(leavesTheFightingStance) {
    openAnimations("Face & walk");
    CHECK(rows::choose("Ready to fight"));
    test::frame();
    CHECK_EQUAL(Stance::args[2].i, 1);
    CHECK_EQUAL(Stance::args[3].i, -1);
    CHECK(rows::choose("Ready to fight"));
    test::frame();
    CHECK_EQUAL(Stance::args[2].i, 0);
}
