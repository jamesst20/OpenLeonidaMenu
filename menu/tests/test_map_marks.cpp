#include "check.hpp"
#include "fake_marks.hpp"
#include "fake_street.hpp"
#include "rows.hpp"

#include "common/map_mark.hpp"

/* The marks of the menu itself. */

using namespace ol;

namespace {

using Street = FakeStreet;
using Add = test::Recorded<menu::natives::mapMarkAdd>;
using Move = test::Recorded<menu::natives::mapMarkMove>;

constexpr uint32_t ours = 0xac3a2a2b;
constexpr int32_t aSecond = 30; /* frames */

int32_t removals;
uint32_t lastRemoved;
int32_t lockDepth;

void start() {
    test::start();
    Street::use();
    FakeMarks::use();
    Add::use();
    Move::use();
    Move::result = 1;
    removals = 0;
    lockDepth = 0;
    test::put(addresses::inventoryLock, &lockDepth);
    test::put(
        addresses::lockEnter, +[](uintptr_t lock) {
            CHECK(lock == reinterpret_cast<uintptr_t>(&lockDepth));
            CHECK_EQUAL(lockDepth, 0);
            lockDepth++;
        });
    test::put(
        addresses::lockLeave, +[](uintptr_t lock) {
            CHECK(lock == reinterpret_cast<uintptr_t>(&lockDepth));
            CHECK_EQUAL(lockDepth, 1);
            lockDepth--;
        });
    test::put(
        menu::addresses::mapMarkRemove, +[](int32_t /*kind*/, uint32_t number) {
            CHECK_EQUAL(lockDepth, 1);
            removals++;
            lastRemoved = number;
        });
    test::putRest(needs<mapMarkNeeds, personNeeds>);
    test::openMenu();
}

} // namespace

TEST(removesOnlyTheMarksOfTheMenu) {
    start();
    FakeMarks::put(1, markStyles::objective, 0, fake::playerPosition);
    FakeMarks::put(2, ours, 0, fake::playerPosition);
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("HUD & map"));
    CHECK(rows::choose("Remove marks left by the menu"));
    CHECK_EQUAL(removals, 1);
    CHECK_EQUAL(lastRemoved, FakeMarks::number(2));
    CHECK_EQUAL(lockDepth, 0);
}

TEST(marksSpawnedPeopleOnTheMap) {
    constexpr uint32_t number = 0x501;
    start();
    Add::result = number;
    CHECK(rows::choose("Objects & effects"));
    CHECK(rows::choose("Show spawned things on the map"));
    test::frames(aSecond);
    CHECK_EQUAL(Add::count, 0);
    CHECK(rows::choose("Animals"));
    CHECK(rows::choose("Get a random one"));
    test::frames(aSecond * 2);
    CHECK_EQUAL(Add::count, 1);
    test::frames(aSecond * 2);
    CHECK_EQUAL(Add::count, 1); /* the same mark moves along */
    CHECK_EQUAL(Move::args[0].u, number);

    test::press(buttons::circle);
    CHECK(rows::choose("Show spawned things on the map"));
    test::frame();
    CHECK_EQUAL(removals, 1);
    CHECK_EQUAL(lastRemoved, number);
    CHECK_EQUAL(lockDepth, 0);
}
