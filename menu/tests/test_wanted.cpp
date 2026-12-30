#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/fight.hpp"
#include "common/map_mark.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

using Level = test::Recorded<natives::wantedLevel>;
using Set = test::Recorded<natives::wantedSet>;
using Clear = test::Recorded<natives::wantedClear>;
using Max = test::Recorded<natives::wantedMax>;
using Points = test::Recorded<natives::wantedPoints>;
using SetMaxPoints = test::Recorded<natives::wantedSetMaxPoints>;
using Difficulty = test::Recorded<menu::natives::policeDifficulty>;
using ResetDifficulty = test::Recorded<menu::natives::policeResetDifficulty>;
using IgnoreCrimes = test::Recorded<menu::natives::crimesIgnore>;
using IgnoredByPolice = test::Recorded<menu::natives::policeIgnore>;
using IgnoredByPeople = test::Recorded<menu::natives::peopleIgnore>;
using IgnoreEvents = test::Recorded<menu::natives::pedIgnoreEvents>;
using Group = test::Recorded<menu::natives::pedGroup>;
using AddMark = test::Recorded<menu::natives::mapMarkAdd>;
using MoveMark = test::Recorded<menu::natives::mapMarkMove>;
using People = test::FakeEntities<1>;

void openWanted(uint64_t level) {
    test::start();
    Level::use();
    Set::use();
    Clear::use();
    Max::use();
    Points::use();
    SetMaxPoints::use();
    Difficulty::use();
    ResetDifficulty::use();
    IgnoreCrimes::use();
    IgnoredByPolice::use();
    IgnoredByPeople::use();
    IgnoreEvents::use();
    test::putRest(needs<Player::wantedNeeds, menu::natives::policeActive, menu::natives::alarmsClear,
                        menu::natives::alarmsOff, menu::natives::angerOff, nearbyNeeds>);
    Level::result = level;
    Max::result = 5;
    Points::result = 1000;
    test::openMenu();
    CHECK(rows::choose("Police & stealth"));
}

/* From the page of the wanted level. */
void chooseIncognito() {
    test::press(buttons::circle);
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Police & stealth"));
    CHECK(rows::choose("Incognito mode"));
}

} // namespace

TEST(showsTheWantedLevel) {
    openWanted(2);
    test::frames(60);
    CHECK(test::shows("2/6"));
    Level::result = 4;
    test::frames(2);
    CHECK(test::shows("4/6"));
}

TEST(setsAndClearsTheStars) {
    openWanted(0);
    CHECK(rows::select("Wanted level"));
    test::press(buttons::padRight);
    CHECK_EQUAL(Set::args[2].u, 1);
    CHECK_EQUAL(SetMaxPoints::count, 0);
    CHECK(test::shows("1/6"));

    CHECK(rows::choose("Clear wanted level"));
    CHECK_EQUAL(Clear::count, 1);
    CHECK_EQUAL(Set::args[2].u, 0);
}

TEST(neverWantedClearsNewStars) {
    openWanted(0);
    CHECK(rows::choose("Never wanted"));
    Clear::use();
    Level::result = 1;
    test::frame();
    CHECK_EQUAL(Clear::count, 1);
}

TEST(neverWantedEndsAChaseWithoutStars) {
    using Active = test::Recorded<menu::natives::policeActive>;
    openWanted(0);
    CHECK(rows::choose("Never wanted"));
    Clear::use();
    Active::use();
    test::frames(120);
    CHECK_EQUAL(Clear::count, 0);
    Active::result = 1;
    test::frame();
    CHECK_EQUAL(Clear::count, 1);
}

TEST(givesTheGameItsOwnLimitBack) {
    openWanted(0);
    CHECK(rows::select("Max wanted level"));
    test::press(buttons::padRight);
    test::frames(120);
    CHECK(SetMaxPoints::count > 0);
    CHECK_EQUAL(Points::args[0].u, 1);
    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(Points::args[0].u, 6);
    CHECK_EQUAL(SetMaxPoints::args[0].u, 999);
}

TEST(repeatsThePoliceDifficultyAndResetsIt) {
    openWanted(0);
    CHECK(rows::select("Police difficulty"));
    CHECK_EQUAL(Difficulty::count, 0);
    test::press(buttons::padRight);
    test::frames(120);
    CHECK(Difficulty::count >= 4 && Difficulty::count <= 6);
    CHECK_EQUAL(Difficulty::args[2].f, 0.01F);
    CHECK_EQUAL(ResetDifficulty::count, 0);

    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(ResetDifficulty::count, 1);
}

TEST(crimesAddNoStarsWhileThePoliceIgnoreThePlayer) {
    openWanted(0);
    CHECK(rows::choose("Police ignore me"));
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);
    const auto calls = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, calls + 3);
    CHECK(rows::choose("Police ignore me"));
    const auto last = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, last);
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 0);
}

TEST(countsNoCrimesUntilItIsOffAgain) {
    openWanted(0);
    CHECK(rows::choose("Crimes add no stars"));
    CHECK_EQUAL(IgnoreCrimes::args[0].u, fake::player.lo);
    CHECK_EQUAL(IgnoreCrimes::args[2].u, 1);
    CHECK_EQUAL(IgnoredByPolice::count, 0);

    /* The game forgets it after each frame. */
    const auto calls = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, calls + 3);
    CHECK(rows::choose("Crimes add no stars"));
    const auto last = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, last);
}

TEST(incognitoHidesThePlayerFromEverybody) {
    openWanted(3);
    chooseIncognito();
    CHECK_EQUAL(IgnoredByPeople::args[2].u, 1);
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 1);
    CHECK_EQUAL(IgnoreCrimes::args[2].u, 1);
    CHECK(Clear::count > 0);

    CHECK(rows::choose("Incognito mode"));
    CHECK_EQUAL(IgnoredByPeople::args[2].u, 0);
    CHECK_EQUAL(IgnoredByPolice::args[2].u, 0);
    const auto calls = IgnoreCrimes::count;
    test::frames(3);
    CHECK_EQUAL(IgnoreCrimes::count, calls);
}

/* --- Marks on the map ------------------------------------------------------------------------ */

namespace {

constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr uint32_t newMark = 0x501;

uint32_t removedMark;
int32_t mapLockDepth;

/* Next to somebody of this group. */
void openWantedNear(uint64_t group) {
    openWanted(0);
    Group::use();
    Group::result = group;
    AddMark::use();
    AddMark::result = newMark;
    MoveMark::use();
    MoveMark::result = 1;
    removedMark = 0;
    mapLockDepth = 0;
    test::put(addresses::inventoryLock, &mapLockDepth);
    test::put(
        addresses::lockEnter, +[](uintptr_t lock) {
            CHECK(lock == reinterpret_cast<uintptr_t>(&mapLockDepth));
            mapLockDepth++;
        });
    test::put(
        addresses::lockLeave, +[](uintptr_t lock) {
            CHECK(lock == reinterpret_cast<uintptr_t>(&mapLockDepth));
            CHECK(mapLockDepth > 0);
            mapLockDepth--;
        });
    People::use(EntityKind::Person);
    People::set(0, kindField, EntityKind::Person);
    People::set(0, placeField, fake::playerPosition);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].u = 100; });
    test::put(
        menu::addresses::mapMarkRemove, +[](int32_t /*kind*/, uint32_t mark) {
            CHECK_EQUAL(mapLockDepth, 1);
            removedMark = mark;
        });
    test::putRest(needs<mapMarkNeeds>);
}

} // namespace

TEST(marksThePoliceOnTheMap) {
    openWantedNear(static_cast<uint64_t>(PersonGroup::Police));
    CHECK(rows::choose("Police on the map"));
    test::frames(8);
    CHECK_EQUAL(AddMark::count, 1);
    CHECK(MoveMark::count > 0);
    CHECK_EQUAL(MoveMark::args[0].u, newMark);
    CHECK_EQUAL(removedMark, 0);

    MoveMark::result = 0; /* the game removed it */
    test::frames(8);
    CHECK(AddMark::count > 1);

    CHECK(rows::choose("Police on the map"));
    CHECK_EQUAL(removedMark, newMark);
    CHECK_EQUAL(mapLockDepth, 0);
}

TEST(marksNobodyElse) {
    openWantedNear(0x1234);
    CHECK(rows::choose("Police on the map"));
    test::frames(8);
    CHECK_EQUAL(AddMark::count, 0);
    CHECK(rows::choose("Police on the map"));
}

TEST(incognitoLeavesNobodyAroundAware) {
    constexpr int32_t framesBetween = 10;
    openWantedNear(0x1234);
    chooseIncognito();
    test::frames(3 * framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 1);
    CHECK_EQUAL(IgnoreEvents::args[0].u, People::handle(0).lo);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 1);

    CHECK(rows::choose("Incognito mode"));
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 2);
    CHECK_EQUAL(IgnoreEvents::args[2].u, 0);
}

TEST(incognitoLeavesFriendsAsTheyAre) {
    constexpr int32_t framesBetween = 10;
    openWantedNear(static_cast<uint64_t>(PersonGroup::Player));
    chooseIncognito();
    test::frames(framesBetween);
    CHECK_EQUAL(IgnoreEvents::count, 0);
    CHECK(rows::choose("Incognito mode"));
}
