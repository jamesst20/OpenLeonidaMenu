#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <bit>
#include <string>

using namespace ol;

namespace {

void framesOf(uint64_t microseconds, int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        test::game.clock += microseconds;
        test::frame();
    }
}

/* How far down the line with this text is, or -1. */
double heightOf(const char *text) {
    for (const auto &[number, object] : fakeGfx.objects) {
        if (object.html.find(text) != std::string::npos) {
            const auto place = object.numbers.find("y");
            return place != object.numbers.end() ? place->second : -1.0;
        }
    }
    return -1.0;
}

} // namespace

TEST(hiddenUnlessEnabled) {
    test::start();
    test::frame();
    test::game.clock += 10'000'000; /* the greeting goes */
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
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Numbers on the screen"));
    CHECK(rows::choose("Temperature unit"));
    test::game.cpuTemperature = 95;
    test::frames(61);
    CHECK(test::shows("#FF4B4B\">203 \u00b0F</font>"));
}

TEST(showsWhatThePoliceDo) {
    using Level = test::Recorded<natives::wantedLevel>;
    using Case = test::Recorded<menu::natives::policeCaseState>;
    using Hidden = test::Recorded<menu::natives::policeHiddenTime>;
    enum CaseState : uint8_t { unseen, seen, searching };
    test::start("police_status=1");
    Level::use();
    Case::use();
    Hidden::use();
    Level::result = 0;
    Hidden::result = 0;
    test::frame();
    CHECK(test::shows("#5CE07A\">Calm</font>"));

    Level::result = 1;
    Case::result = unseen;
    test::frame();
    CHECK(test::shows("#FFC83C\">1 star, on their way</font>"));

    Case::result = seen;
    test::frame();
    CHECK(test::shows("#FF4B4B\">1 star, chasing you</font>"));

    Level::result = 3;
    Case::result = searching;
    Hidden::result = std::bit_cast<uint32_t>(12.7F);
    test::frame();
    CHECK(test::shows("#FFC83C\">3 stars, searching for you, 12 s</font>"));
}

TEST(theNumbersStandBelowEachOtherWithoutGaps) {
    test::start("fps=1\npolice_status=1\ncpu_temperature=1\nfan_speed=1");
    test::Recorded<natives::wantedLevel>::use();
    test::Recorded<menu::natives::policeCaseState>::use();
    test::Recorded<menu::natives::policeHiddenTime>::use();
    test::frames(2);
    const double rate = heightOf("  FPS");
    const double police = heightOf("POLICE");
    const double cpu = heightOf("CPU");
    const double fan = heightOf("FAN");
    CHECK(rate > 0.0);
    CHECK(police > rate);
    CHECK(cpu > police);
    CHECK_EQUAL(fan - cpu, cpu - police);

    test::start("cpu_temperature=1");
    test::frames(2);
    CHECK_EQUAL(heightOf("CPU"), rate); /* the first line is always at the top */
}
