#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

using namespace ol;

namespace {

int32_t runs;
std::string order;

void countRun() {
    runs++;
}

/* Frames of a tenth of a second. */
void slowFrames(int32_t frames) {
    for (int32_t i = 0; i < frames; i++) {
        test::game.clock += 100'000;
        test::frame();
    }
}

void start() {
    runs = 0;
    order.clear();
    test::start();
    test::frame();
}

} // namespace

TEST(runsATaskOnceAfterSomeFrames) {
    start();
    const Task task = Scheduler::later({.frames = 3}, countRun);
    CHECK(task);
    test::frames(2);
    CHECK_EQUAL(runs, 0);
    test::frame();
    CHECK_EQUAL(runs, 1);
    CHECK(!task);
    test::frames(10);
    CHECK_EQUAL(runs, 1);
}

TEST(runsATaskWithoutAWaitInTheNextFrame) {
    start();
    test::onFrame = [] {
        test::onFrame = nullptr;
        Scheduler::later({}, countRun);
    };
    test::frame();
    CHECK_EQUAL(runs, 0);
    test::frame();
    CHECK_EQUAL(runs, 1);
}

TEST(waitsForRealSeconds) {
    start();
    Scheduler::later({.seconds = 0.45F}, countRun);
    slowFrames(4);
    CHECK_EQUAL(runs, 0);
    slowFrames(1);
    CHECK_EQUAL(runs, 1);
}

TEST(waitsForTheLongerOfFramesAndSeconds) {
    start();
    Scheduler::later({.frames = 5, .seconds = 0.15F}, countRun);
    slowFrames(4);
    CHECK_EQUAL(runs, 0);
    slowFrames(1);
    CHECK_EQUAL(runs, 1);
    Scheduler::later({.frames = 1, .seconds = 0.25F}, countRun);
    slowFrames(2);
    CHECK_EQUAL(runs, 1);
    slowFrames(1);
    CHECK_EQUAL(runs, 2);
}

TEST(repeatsATaskUntilItIsCancelled) {
    start();
    Task task = Scheduler::every({.frames = 4}, countRun);
    test::frames(3);
    CHECK_EQUAL(runs, 0);
    test::frames(9);
    CHECK_EQUAL(runs, 3);
    task.cancel();
    CHECK(!task);
    test::frames(10);
    CHECK_EQUAL(runs, 3);
}

TEST(keepsThePaceOfSeconds) {
    start();
    Scheduler::every({.seconds = 0.25F}, countRun);
    slowFrames(50);
    CHECK_EQUAL(runs, 20);
}

TEST(aTaskCanCancelItselfAndOthers) {
    static Task self;
    static Task other;
    start();
    self = Scheduler::every({.frames = 1}, [] {
        countRun();
        self.cancel();
        other.cancel();
    });
    other = Scheduler::every({.frames = 1}, countRun);
    test::frames(5);
    CHECK_EQUAL(runs, 1);
}

TEST(aTaskCanStartAnother) {
    start();
    Scheduler::later({.frames = 1}, [] { Scheduler::later({.frames = 1}, countRun); });
    test::frame();
    CHECK_EQUAL(runs, 0);
    test::frame();
    CHECK_EQUAL(runs, 1);
}

TEST(tasksRememberWhatTheyNeed) {
    static Vec3 seen;
    static Entity seenEntity;
    start();
    const Vec3 place = {.x = 1.0F, .y = 2.0F, .z = 3.0F};
    const Entity entity({.lo = 7, .hi = 8});
    Scheduler::later({.frames = 1}, [place, entity] {
        seen = place;
        seenEntity = entity;
    });
    test::frame();
    CHECK_EQUAL(seen.z, 3.0F);
    CHECK(seenEntity == entity);
}

TEST(runsTheOldestTaskFirst) {
    start();
    Task gap = Scheduler::later({.frames = 9}, countRun);
    Scheduler::later({.frames = 2}, [] { order += 'a'; });
    gap.cancel();
    Scheduler::later({.frames = 2}, [] { order += 'b'; }); /* in the place of the first one */
    test::frames(2);
    CHECK_EQUAL(order, "ab");
}

TEST(saysWhenThereIsNoRoom) {
    start();
    Task first = Scheduler::every({.frames = 1}, countRun);
    for (int32_t i = 1; i < Scheduler::mostTasks; i++) {
        CHECK(Scheduler::every({.frames = 1}, countRun));
    }
    CHECK(!Scheduler::later({.frames = 1}, countRun));
    test::frame();
    CHECK_EQUAL(runs, Scheduler::mostTasks);
    first.cancel();
    CHECK(Scheduler::later({.frames = 1}, countRun));
}

TEST(anOldTaskDoesNotCancelANewOne) {
    start();
    Task old = Scheduler::later({.frames = 1}, countRun);
    test::frame();
    const Task fresh = Scheduler::later({.frames = 5}, countRun);
    old.cancel();
    CHECK(fresh);
}

TEST(aLoadingScreenStopsTheTime) {
    start();
    Scheduler::later({.frames = 3}, countRun);
    Scheduler::later({.seconds = 0.5F}, countRun);
    slowFrames(1);
    test::game.loading = 1;
    slowFrames(50);
    CHECK_EQUAL(runs, 0);
    test::game.loading = 0;
    while (!isInPlay()) {
        slowFrames(1);
    }
    CHECK_EQUAL(runs, 0);
    slowFrames(5);
    CHECK_EQUAL(runs, 2);
}

TEST(loadingTheMenuAgainForgetsTheTasks) {
    start();
    const Task task = Scheduler::every({.frames = 1}, countRun);
    test::start();
    CHECK(!task);
    test::frames(5);
    CHECK_EQUAL(runs, 0);
}
