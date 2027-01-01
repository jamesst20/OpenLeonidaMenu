#include "check.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include <cstring>
#include <map>

/* Things to do, moods and walks of the Animations Menu. */

using namespace ol;

namespace {

using Do = test::Recorded<menu::natives::pedDo>;
using Mood = test::Recorded<menu::natives::pedMood>;
using ClearMood = test::Recorded<menu::natives::pedClearMood>;
using Stop = test::Recorded<natives::pedStopTasks>;
using Health = test::Recorded<natives::entityHealth>;

constexpr size_t originField = 0x100;

void openAnimations(const char *page) {
    test::start();
    Do::use();
    Mood::use();
    ClearMood::use();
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

constexpr uint32_t ownSet = 7;
constexpr uint32_t otherSet = 8;
constexpr uint32_t heels = 0x2fe5af54;
constexpr uint32_t wounded = 0x020cd766;

struct {
    uint32_t set;
    uint8_t hasSetChanged;
    std::map<uint64_t, uint32_t> tags;
} body;

void openWalks() {
    body = {.set = ownSet};
    openAnimations("Mood & walk");
    test::put(menu::addresses::pedClothing, +[](uint32_t) { return reinterpret_cast<uintptr_t>(&body.set); });
    test::put(menu::addresses::pedMovement, +[](uint32_t) { return reinterpret_cast<uintptr_t>(&body.hasSetChanged); });
    test::put(menu::addresses::pedEvents, +[](uint32_t) { return reinterpret_cast<uintptr_t>(&body.tags); });
    test::put(
        menu::addresses::animationTagWrite, +[](uintptr_t tags, uint64_t tag, const void *value, uint32_t) {
            (*reinterpret_cast<decltype(body.tags) *>(tags))[tag] = *static_cast<const uint32_t *>(value);
        });
    for (const ValueId place :
         {menu::values::clothingWalkSet, menu::values::movementWalkSetChanged, menu::values::eventsAnimationTags}) {
        test::put(place, 0);
    }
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

TEST(keepsAMoodUntilItIsNormalAgain) {
    openAnimations("Mood & walk");
    CHECK(rows::select("Mood"));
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

TEST(putsTheOwnWalksBackAfterTheHeels) {
    openWalks();
    CHECK(rows::select("Walk"));
    test::press(buttons::padRight);
    CHECK_EQUAL(body.set, heels);
    CHECK_EQUAL(body.hasSetChanged, 1);
    test::frames(240);
    CHECK_EQUAL(body.set, heels);
    test::press(buttons::padLeft);
    CHECK_EQUAL(body.set, ownSet);
}

TEST(keepsTheWalksThatThePlayerGetsMeanwhile) {
    openWalks();
    CHECK(rows::select("Walk"));
    test::press(buttons::padRight);
    body.set = otherSet;
    test::frames(240);
    CHECK_EQUAL(body.set, heels);
    test::press(buttons::padLeft);
    CHECK_EQUAL(body.set, otherSet);
}

TEST(standsUpAgainAfterBeingWounded) {
    openWalks();
    CHECK(rows::select("Walk"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK_EQUAL(body.set, ownSet);
    CHECK_EQUAL(body.tags[textKeyOf("dazed")], 0x3f800000);
    test::press(buttons::padRight);
    CHECK_EQUAL(body.tags[textKeyOf("dazed")], 0);
    CHECK_EQUAL(body.tags[wounded], 3);
    for (int32_t i = 0; i < 3; ++i) {
        test::press(buttons::padLeft);
    }
    CHECK_EQUAL(body.tags[wounded], 0);
}

TEST(walksNormallyBeforeTheMenuIsLoadedAgain) {
    openWalks();
    CHECK(rows::select("Walk"));
    test::press(buttons::padRight);
    CHECK_EQUAL(body.set, heels);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(10);
    CHECK_EQUAL(body.set, ownSet);
    test::game.host.shared->leave.isAsked = 0;
}
