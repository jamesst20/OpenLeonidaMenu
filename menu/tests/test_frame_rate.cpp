#include "check.hpp"
#include "game.hpp"

#include "misc/frame_rate.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

constexpr float usualStep = 1.0F / 30.0F;
constexpr float ourStep = 0.000333F;

uint32_t limit;
float step;

void begin(const char *settings) {
    test::start(settings);
    test::put(menu::addresses::frameTime, &limit);
    test::put(menu::addresses::shortestStep, &step);
}

void beginNormally(const char *settings) {
    limit = 33'333;
    step = usualStep;
    begin(settings);
}

void chooseIt() {
    test::openMenu();
    if (!test::select("60 FPS")) { /* the menu opens where it was left */
        CHECK(test::choose("Misc Menu"));
    }
    CHECK(test::choose("60 FPS"));
    test::press(test::openCombo);
}

} // namespace

TEST(changesNothingUnlessAsked) {
    beginNormally("");
    test::frames(5);
    CHECK_EQUAL(limit, 33'333U);
    CHECK_EQUAL(step, usualStep);
}

TEST(takesTheLimitAwayAndGivesItBack) {
    beginNormally("");
    chooseIt();
    CHECK_EQUAL(limit, 16'666U);
    CHECK_EQUAL(step, ourStep);
    CHECK_EQUAL(frameRateLimit(), 60);
    chooseIt();
    CHECK_EQUAL(limit, 33'333U);
    CHECK_EQUAL(step, usualStep);
    CHECK_EQUAL(frameRateLimit(), 30);
}

TEST(comesBackWhenTheGameSetsItsOwn) {
    beginNormally("sixty_fps=1");
    test::frame();
    limit = 25'000; /* such as another picture mode */
    step = 0.025F;
    test::frame();
    CHECK_EQUAL(limit, 16'666U);
    CHECK_EQUAL(step, ourStep);
    chooseIt();
    CHECK_EQUAL(limit, 25'000U);
    CHECK_EQUAL(step, 0.025F);
}

TEST(alsoWorksInLoadingScreens) {
    beginNormally("sixty_fps=1");
    test::frame();
    test::game.loading = 1;
    limit = 33'333;
    step = usualStep;
    test::frame();
    CHECK_EQUAL(limit, 16'666U);
    CHECK_EQUAL(step, ourStep);
}

TEST(cleansUpAfterAnEarlierMenuThatWasOn) {
    limit = 16'666;
    step = ourStep;
    begin("");
    test::frame();
    CHECK_EQUAL(limit, 33'333U);
    CHECK_EQUAL(step, usualStep);
}

TEST(leavesWhatIsNoFrameTimeAlone) {
    for (const uint32_t strange : {0U, 7U, 4'000'000U}) {
        limit = strange;
        step = usualStep;
        begin("sixty_fps=1");
        test::frames(3);
        CHECK_EQUAL(limit, strange);
        CHECK_EQUAL(step, usualStep);
    }
    limit = 33'333;
    step = 5.0F;
    begin("sixty_fps=1");
    test::frames(3);
    CHECK_EQUAL(limit, 33'333U);
    CHECK_EQUAL(step, 5.0F);
}

TEST(turnEverythingOffEndsItToo) {
    beginNormally("sixty_fps=1");
    test::frame();
    CHECK_EQUAL(limit, 16'666U);
    test::openMenu();
    CHECK(test::choose("Turn everything off"));
    test::frame();
    CHECK_EQUAL(limit, 33'333U);
    CHECK_EQUAL(step, usualStep);
}
