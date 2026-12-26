#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <bit>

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
    test::start("frame_time=1");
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

TEST(showsTheFanSpeed) {
    test::start("fan_speed=1");
    test::frame();
    CHECK(test::shows("#B4B4B4\">--</font>"));
    test::game.fanSpeed = 33;
    test::frames(61);
    CHECK(test::shows("#5CE07A\">33 %</font>"));
    test::game.fanSpeed = 90;
    test::frames(61);
    CHECK(test::shows("#FF4B4B\">90 %</font>"));
}

TEST(showsTheTemperatures) {
    test::start("cpu_temperature=1\ngpu_temperature=1");
    test::game.cpuTemperature = 60;
    test::game.chipTemperature = 0;
    test::frames(61);
    CHECK(test::shows("#5CE07A\">60 \u00b0C</font>"));
    CHECK(test::shows("#B4B4B4\">--</font>"));
    test::openMenu();
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("Overlay Menu"));
    CHECK(test::choose("Temperature unit"));
    test::game.cpuTemperature = 95;
    test::frames(61);
    CHECK(test::shows("#FF4B4B\">203 \u00b0F</font>"));
}

TEST(showsWhatThePoliceDo) {
    using Level = test::Recorded<natives::wantedLevel>;
    using Active = test::Recorded<menu::natives::policeActive>;
    using Hidden = test::Recorded<menu::natives::policeHiddenTime>;
    test::start("police_status=1");
    Level::use();
    Active::use();
    Hidden::use();
    Level::result = 0;
    Active::result = 0;
    Hidden::result = 0;
    test::frame();
    CHECK(test::shows("#5CE07A\">Calm</font>"));

    Active::result = 1; /* before the first star */
    test::frame();
    CHECK(test::shows("#FF4B4B\">chasing you</font>"));
    Level::result = 1;
    test::frame();
    CHECK(test::shows("#FF4B4B\">1 star, chasing you</font>"));

    Level::result = 3;
    Hidden::result = std::bit_cast<uint32_t>(12.7F);
    test::frame();
    CHECK(test::shows("#FFC83C\">3 stars, searching for you, 12 s</font>"));
}

/* --- More than the frame rate ---------------------------------------------------------------- */

TEST(theLowsShowStutterThatTheRateHides) {
    test::start("fps=1\nfps_lows=1");
    test::game.clock = 1;
    test::frame();
    framesOf(16'667, 40);
    CHECK(test::shows("1% LOW  </font>"));
    CHECK(test::shows("#B4B4B4\">--</font>")); /* too few frames */
    framesOf(16'667, 250);
    framesOf(100'000, 2); /* of about 300 frames */
    framesOf(16'667, 40);
    CHECK(test::shows(">60</font>"));
    CHECK(test::shows("#FF4B4B\">14</font>")); /* three frames: 100, 100 and 17 ms */
    CHECK(test::shows("SLOWEST  100.0 ms"));
    framesOf(16'667, 700); /* long ago */
    CHECK(test::shows("SLOWEST  16.7 ms"));
}

TEST(drawsABarForEachOfTheLastFrames) {
    using Bar = test::Recorded<menu::natives::drawBar>;
    constexpr int32_t bars = 60;
    constexpr int32_t backAndLine = 2;
    test::start("fps_graph=1");
    test::game.clock = 1;
    test::frame();
    Bar::use();
    framesOf(16'667, 1);
    CHECK_EQUAL(Bar::count, 1 + backAndLine);
    framesOf(16'667, 100);
    Bar::count = 0;
    framesOf(16'667, 1);
    CHECK_EQUAL(Bar::count, bars + backAndLine);
}

TEST(theColorsFollowTheLimitOfTheGame) {
    uint32_t time = 16'666;
    test::start("fps=1");
    test::put(menu::addresses::frameTime, &time);
    test::game.clock = 1;
    framesOf(33'333, 40);
    CHECK(test::shows("#FF4B4B\">30</font>"));
    time = 33'333;
    framesOf(33'333, 40);
    CHECK(test::shows("#5CE07A\">30</font>"));
}

TEST(showsThePlaceAndTheTime) {
    test::start("overlay_position=1");
    test::frame();
    CHECK(test::shows("POSITION  </font>"));
    CHECK(!test::shows("GAME TIME"));
}

TEST(goesToAnyCornerInAnySize) {
    for (const char *settings : {"fps=1\noverlay_place=1", "fps=1\noverlay_place=2", "fps=1\noverlay_place=3",
                                 "fps=1\noverlay_place=4"}) {
        test::start(settings);
        framesOf(16'667, 40);
        CHECK(test::shows(">60</font>"));
    }
    test::start("fps=1\noverlay_size=2");
    framesOf(16'667, 40);
    CHECK(test::shows("size=\"60\" color=\"#5CE07A\">60</font>"));
}
