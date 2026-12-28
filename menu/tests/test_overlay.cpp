#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

void framesOf(uint64_t microseconds, int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        test::game.clock += microseconds;
        test::frame();
    }
}

} // namespace

TEST(hiddenUnlessEnabled) {
    test::start();
    framesOf(16'667, 40);
    CHECK_EQUAL(fakeGfx.text, "");
}

TEST(showsTheFrameRate) {
    test::start("fps=1");
    test::game.clock = 1;
    test::frame();
    CHECK(test::shows("#B4B4B4\">--</font>"));
    framesOf(16'667, 40);
    CHECK(test::shows("size=\"46\" color=\"#5CE07A\">60</font>"));
    CHECK(test::shows("size=\"26\" color=\"#D2D2D2\">  FPS</font>"));
}

TEST(showsTheFrameTimeBesideIt) {
    test::start("fps=1\nframe_time=1");
    framesOf(40'000, 40);
    CHECK(test::shows("#FFC83C\">25</font>"));
    CHECK(test::shows("  FPS  40.0 ms<"));
    framesOf(100'000, 40);
    CHECK(test::shows("#FF4B4B\">10</font>"));

    test::openMenu();
    CHECK(test::shows("Main Menu"));
    CHECK(test::shows("  FPS  "));
}

TEST(showsTheFrameTimeByItself) {
    test::start("frame_time=1");
    framesOf(40'000, 40);
    CHECK(test::shows("#FFC83C\">40.0</font>"));
    CHECK(test::shows("#D2D2D2\">  ms</font>"));
    CHECK(!test::shows("FPS"));
}

TEST(countsFramesWithoutTheMenu) {
    test::start("fps=1");
    for (int32_t i = 0; i < 40; i++) {
        test::game.frameIndex++;
        framesOf(33'333, 1);
    }
    CHECK(test::shows(">60</font>"));
}

/* Such as the pause menu, opened and closed again quickly. */
TEST(aShortPauseIsNotASlowFrame) {
    test::start("fps=1");
    framesOf(16'667, 70);
    framesOf(1'500'000, 1);
    framesOf(16'667, 40);
    CHECK(test::shows(">60</font>"));
}

TEST(aPauseIsNotASlowFrame) {
    test::start("fps=1");
    framesOf(16'667, 40);
    framesOf(10'000'000, 1);
    CHECK(test::shows(">60</font>"));
    test::game.clock = 5;
    test::frame();
    CHECK(test::shows(">60</font>"));
    framesOf(33'333, 40);
    CHECK(test::shows(">30</font>"));
}
