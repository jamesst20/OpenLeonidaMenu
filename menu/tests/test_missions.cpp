#include "check.hpp"
#include "fake_car.hpp"
#include "fake_missions.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/map_mark.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;
using AddMark = test::Recorded<menu::natives::mapMarkAdd>;
using LeaveVehicle = test::Recorded<menu::natives::pedLeaveVehicle>;

constexpr int32_t teleportFrames = 200; /* it waits for the world to load */
constexpr Vec3 somewhere = {.x = 100.0F, .y = 200.0F, .z = 30.0F};

void start() {
    test::start();
    Place::use();
    AddMark::use();
    LeaveVehicle::use();
    test::putRest(needs<Player::teleportNeeds>);
    test::putRest(needs<mapMarkNeeds>);
}

void openGroup(const char *name) {
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Missions"));
    CHECK(rows::choose(name));
}

} // namespace

TEST(listsTheStoryByWhatTheGameSays) {
    start();
    FakeMissions missions;
    const uint32_t done = missions.add("First", FakeMissions::story, FakeMissions::open | FakeMissions::done);
    const uint32_t offered = missions.add("Second", FakeMissions::story, FakeMissions::open);
    const uint32_t paused = missions.add("Third", FakeMissions::story, FakeMissions::seen);
    const uint32_t locked = missions.add("Fourth", FakeMissions::story, 0);
    missions.offer(offered, true);
    missions.addToStory(1, done, 1001);
    missions.addToStory(2, offered, 1002);
    missions.addToStory(3, paused, 1003);
    missions.addToStory(4, locked, 1004);
    missions.addToStory(5, missions.addTitle("Fifth"), 1005);
    openGroup("Story");
    CHECK(test::shows("Available (1)"));
    CHECK(test::shows("Not offered now (1)"));
    CHECK(test::shows("Done (1)"));
    CHECK(test::shows("Locked (1)"));
    CHECK(test::shows("Not known (1)"));
    CHECK(!test::shows("Running (1)"));
    CHECK_EQUAL(missions.locks(), 0);

    CHECK(rows::choose("Fourth"));
    CHECK(test::shows("Locked"));
    CHECK(test::shows("4"));
}

TEST(showsAMissionThatStartsWhileItsPageIsOpen) {
    start();
    FakeMissions missions;
    const uint32_t mission = missions.add("First", FakeMissions::story, FakeMissions::open);
    missions.offer(mission, true);
    missions.setState(mission, 0);
    missions.addToStory(1, mission, 1001);
    openGroup("Story");
    CHECK(rows::choose("First"));
    CHECK(test::shows("Available"));
    missions.setState(mission, 1);
    test::frames(2);
    CHECK(test::shows("Running"));
}

TEST(partsOfAMissionAreOneRow) {
    start();
    FakeMissions missions;
    const uint32_t notTaken = missions.add("Heist", FakeMissions::story, 0);
    const uint32_t taken = missions.add("Heist", FakeMissions::story, FakeMissions::done, somewhere);
    const uint32_t other = missions.add("Heist", FakeMissions::story, 0);
    missions.addToStory(1, missions.addTitle("Heist"), 1001);
    missions.addToStory(1, notTaken, 1001);
    missions.addToStory(1, taken, 1001);
    missions.addToStory(2, other, 1002);
    openGroup("Story");
    CHECK(test::shows("Done (1)"));
    CHECK(test::shows("Locked (1)"));
    CHECK(rows::choose("Heist"));
    CHECK(rows::choose("Go to its start"));
    test::frames(teleportFrames);
    CHECK_EQUAL(Place::argument<Vec3>(2).x, somewhere.x);
}

TEST(contactsAreWhatTheStoryDoesNotHave) {
    start();
    FakeMissions missions;
    missions.addToStory(1, missions.add("Prologue", FakeMissions::story, 0), 1001);
    missions.add("Stranger", FakeMissions::story, 0);
    missions.add("Errand", FakeMissions::story, 0);
    missions.add("Errand", FakeMissions::story, FakeMissions::done);
    missions.add("Sprint", FakeMissions::race, 0);
    openGroup("Contacts & strangers");
    CHECK(test::shows("Stranger"));
    CHECK(test::shows("Done (1)"));
    CHECK(test::shows("Locked (1)"));
    CHECK(!test::shows("Prologue"));
    CHECK(!test::shows("Sprint"));
    test::press(buttons::circle);
    CHECK(rows::choose("Races & challenges"));
    CHECK(test::shows("Sprint"));
}

TEST(marksTheStartOfAMission) {
    start();
    FakeMissions missions;
    missions.add("Stranger", FakeMissions::story, 0, somewhere);
    missions.add("Nowhere", FakeMissions::story, 0, {});
    openGroup("Contacts & strangers");
    CHECK(rows::choose("Stranger"));
    CHECK(rows::choose("Mark its start on the map"));
    CHECK_EQUAL(AddMark::argument<Vec3>(1).y, somewhere.y);
    CHECK(rows::choose("Remove the mark"));
    test::press(buttons::circle);
    CHECK(rows::choose("Nowhere"));
    CHECK(rows::choose("Go to its start"));
    CHECK(test::game.message.find("no place") != std::string::npos);
    test::frames(teleportFrames);
    CHECK_EQUAL(Place::count, 0);
}

TEST(goesToTheStartWithoutTheCar) {
    start();
    FakeCar::use({}, {});
    FakeMissions missions;
    missions.add("Stranger", FakeMissions::story, 0, somewhere);
    openGroup("Contacts & strangers");
    CHECK(rows::choose("Stranger"));
    CHECK(rows::choose("Go to its start"));
    CHECK_EQUAL(LeaveVehicle::count, 1);
    test::frames(5);
    CHECK_EQUAL(Place::count, 0);
    test::put(natives::pedVehicle, +[](NativeContext *context) { context->result[0].u = 0; });
    test::frames(teleportFrames);
    CHECK_EQUAL(Place::argument<Vec3>(2).x, somewhere.x);
}

TEST(emptyListsAreNotAProblem) {
    start();
    const FakeMissions missions;
    openGroup("Activities");
    CHECK(test::shows("known by the game"));
}

namespace {

FakeMissions *fake; /* that the natives below work on */

struct Character {
    uint32_t unknown;
    uint32_t name;
};

Character character;
TimeOfDay now;

/* The game's part in it. */
void useReplayNatives(FakeMissions &missions) {
    fake = &missions;
    character.name = textKeyOf("jason");
    now = {.hour = 12};
    test::put(menu::addresses::characterOf, +[](uintptr_t) { return &character; });
    test::put(addresses::clock, &now);
    test::put(natives::timeSet, +[](NativeContext *context) { now.hour = context->args[0].i; });
    test::putRest(needs<World::timeNeeds>);
    test::put(
        menu::natives::missionScriptSwitch, +[](NativeContext *context) {
            CHECK_EQUAL(context->args[1].u, 7U);
            fake->offer(static_cast<uint32_t>(context->args[0].u), context->args[2].u != 0);
        });
    test::put(
        menu::natives::missionFlagSet, +[](NativeContext *context) {
            fake->flags(static_cast<uint32_t>(context->args[0].u)) |= 1U << context->args[1].u;
        });
    test::put(
        menu::natives::missionFlagClear, +[](NativeContext *context) {
            fake->flags(static_cast<uint32_t>(context->args[0].u)) &= ~(1U << context->args[1].u);
        });
}

void openMission(const char *title) {
    openGroup("Contacts & strangers");
    CHECK(rows::choose(title));
}

void backToMissions() {
    test::press(buttons::circle);
    test::press(buttons::circle);
}

bool helpHas(const char *text) {
    return test::game.message.find(text) != std::string::npos;
}

constexpr uint32_t doneFlags = FakeMissions::open | FakeMissions::done;

} // namespace

TEST(offersADoneMissionAgainAndPutsItBack) {
    start();
    FakeMissions missions;
    useReplayNatives(missions);
    const uint32_t mission = missions.add("Stranger", FakeMissions::story, doneFlags);
    openMission("Stranger");
    CHECK(rows::choose("Offer it again"));
    CHECK(test::shows(">Replay this mission?<"));
    CHECK(!missions.isOffered(mission));
    CHECK(test::choose("Yes"));
    CHECK(missions.isOffered(mission));
    CHECK_EQUAL(missions.flags(mission), FakeMissions::open);

    test::frames(60);
    backToMissions();
    CHECK(rows::choose("Put it back as it was"));
    CHECK(test::shows(">Mark the mission as done?<"));
    CHECK(test::choose("Yes"));
    CHECK(!missions.isOffered(mission));
    CHECK_EQUAL(missions.flags(mission), doneFlags);
    CHECK(test::shows("none"));
}

TEST(replayIsOverWhenTheMissionIsDoneAgain) {
    start();
    FakeMissions missions;
    useReplayNatives(missions);
    const uint32_t mission = missions.add("Stranger", FakeMissions::story, doneFlags);
    openMission("Stranger");
    CHECK(rows::choose("Offer it again"));
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(missions.flags(mission), FakeMissions::open);
    test::frames(60);

    /* The player does it, and the game marks it as done. */
    missions.setState(mission, 1);
    test::frames(60);
    backToMissions();
    CHECK(test::shows("running"));
    CHECK(rows::choose("Put it back as it was")); /* it would only be refused, so there is no question */
    CHECK(helpHas("Leave the mission first"));
    missions.flags(mission) = doneFlags;
    missions.offer(mission, false);
    missions.setState(mission, -1);
    test::frames(60);
    CHECK(helpHas("replay is over"));
    CHECK(test::shows("none"));
}

TEST(saysWhoAndWhenAMissionNeeds) {
    start();
    FakeMissions missions;
    useReplayNatives(missions);
    const uint32_t mission = missions.add("Stranger", FakeMissions::story, doneFlags);
    missions.need(mission, textKeyOf("lucia"), 17, 10); /* at night */
    openMission("Stranger");
    CHECK(test::shows("Lucia, 17:00 to 10:00"));
    CHECK(rows::choose("Offer it again"));
    CHECK(test::choose("Yes"));
    CHECK(helpHas("needs Lucia, opens at 17:00"));
    CHECK(rows::choose("Set the clock for it"));
    CHECK_EQUAL(now.hour, 17);
    test::frames(2);
    CHECK(rows::choose("Set the clock for it"));
    CHECK(test::shows("The time is right already"));
    backToMissions();
    CHECK(test::shows("needs Lucia"));
    CHECK(!test::shows("opens at"));
    character.name = textKeyOf("lucia");
    now.hour = 3;
    missions.setState(mission, 0);
    test::frames(2);
    CHECK(test::shows("waits at its start"));
    now.hour = 10;
    test::frames(2);
    CHECK(test::shows("opens at 17:00"));
}

TEST(aMissionForEveryoneNeedsNothing) {
    start();
    FakeMissions missions;
    useReplayNatives(missions);
    missions.add("Stranger", FakeMissions::story, doneFlags);
    openMission("Stranger");
    CHECK(!test::shows(">Needs<"));
    CHECK(!test::shows("Set the clock for it"));
}

TEST(gameStopsOfferingAReplayThatIsOver) {
    start();
    FakeMissions missions;
    useReplayNatives(missions);
    const uint32_t mission = missions.add("Stranger", FakeMissions::story, doneFlags);
    openMission("Stranger");
    CHECK(rows::choose("Offer it again"));
    CHECK(test::choose("Yes"));
    missions.setState(mission, 1);
    test::frames(60);
    missions.flags(mission) = doneFlags;
    missions.setState(mission, 0);
    CHECK(missions.isOffered(mission));
    test::frames(60);
    CHECK(!missions.isOffered(mission));
    CHECK(helpHas("replay is over"));
}

TEST(undoneMissionCanBePutBackAfterARestart) {
    start();
    FakeMissions missions;
    const uint32_t mission = missions.add("Stranger", FakeMissions::story, FakeMissions::open);
    missions.offer(mission, true);
    CHECK_EQUAL(mission, 1U);
    test::start("mission_replay=000001000001\n"); /* this one, and that it was undone */
    missions.offer(mission, true);                /* puts the lists into the new game */
    test::putRest(needs<Player::teleportNeeds>);
    useReplayNatives(missions);
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Missions"));
    CHECK(rows::choose("Put it back as it was"));
    CHECK_EQUAL(missions.flags(mission), FakeMissions::open);
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(missions.flags(mission), doneFlags);
    CHECK(!missions.isOffered(mission));
}

TEST(doesNotReplayWhatIsNotReady) {
    start();
    FakeMissions missions;
    useReplayNatives(missions);
    const uint32_t open = missions.add("Open", FakeMissions::story, FakeMissions::open);
    const uint32_t held = missions.add("Held", FakeMissions::story, doneFlags | FakeMissions::heldBack);
    const uint32_t done = missions.add("Finished", FakeMissions::story, doneFlags);
    const uint32_t running = missions.add("Now", FakeMissions::story, FakeMissions::open);
    missions.setState(running, 1);
    openMission("Open");
    const auto tryIt = [] {
        CHECK(rows::choose("Offer it again"));
        test::press(buttons::cross);
        test::press(buttons::circle);
    };
    tryIt();
    CHECK(helpHas("Only a mission that is done"));
    CHECK(rows::choose("Held"));
    tryIt();
    CHECK(helpHas("holds this mission back"));
    CHECK(rows::choose("Finished"));
    tryIt();
    CHECK(helpHas("Finish the current mission"));
    CHECK(!missions.isOffered(open) && !missions.isOffered(held) && !missions.isOffered(done));
}
