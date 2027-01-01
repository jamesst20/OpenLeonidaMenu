#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/panel.hpp"
#include "core/view.hpp"
#include "core/wheel.hpp"
#include "ol/ol.hpp"

#include <cmath>
#include <string>

using namespace ol;

namespace {

constexpr uint32_t hold = buttons::r3 | buttons::padLeft;
constexpr uint64_t pause = 5'000'000; /* microseconds without a frame */

/* A game with all that a row can be added to, and with a flag on the quick wheel. */
class SpeedGame {
  public:
    explicit SpeedGame(const std::string &settings = "") {
        test::useShortcuts(true);
        test::start((settings + "quick_wheel_rows=inner/flag\n").c_str());
        speed = 1.0F;
        health = 100;
        test::put(addresses::scriptTimeScale, &speed);
        test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].i = health; });
        test::frame();
    }

    SpeedGame(const SpeedGame &) = delete;
    SpeedGame &operator=(const SpeedGame &) = delete;

    ~SpeedGame() {
        test::onFrame = nullptr;
        test::onStop = nullptr;
        test::frame();
        test::useShortcuts(false);
    }

    [[nodiscard]] static bool standsStill() { return speed == World::slowest; }

    static void openWheel() {
        test::frame(buttons::r3);
        test::frame(hold);
        CHECK(isQuickWheelOpen());
    }

    static void openAddTo() {
        test::openMenu();
        if (!test::shows(">Inner Page<")) { /* the categories start with it */
            CHECK(test::choose("Inner"));
        }
        CHECK(test::select("Flag"));
        CHECK_EQUAL(speed, 1.0F);
        test::press(buttons::triangle);
        test::frame();
        CHECK(test::shows(">Add to: Flag<"));
    }

    static inline float speed; /* what the game reads */
    static inline int32_t health;
};

const View &shownView() {
    static View view;
    CHECK(copyView(view));
    return view;
}

/* Each time, the game stands still at first, and `end` makes it go on. */
template <typename Open> void endsWith(Open open, void (*end)()) {
    const SpeedGame game;
    open();
    CHECK(SpeedGame::standsStill());
    end();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

/* What ends the wheel and the window alike. */
template <typename Open> void endsWithTheGame(Open open) {
    endsWith(open, [] {
        SpeedGame::health = 0;
        test::frame(buttons::padLeft);
    });
    endsWith(open, [] {
        test::game.loading = 1;
        test::frame(buttons::padLeft);
    });
    endsWith(open, [] { /* the pause menu: the controller is read, but there is no frame */
                        test::game.clock += pause;
                        ol_core_pad(0, 0, 0, 0, 0, 0);
    });
    endsWith(open, [] {
        test::game.isHudVisible = false; /* a scene */
        for (int32_t i = 0; i < 40; i++) {
            test::frame(buttons::padLeft);
        }
    });
    endsWith(open, [] {
        test::game.host.shared->leave.isAsked = 1;
        test::frame(buttons::padLeft);
        test::frame(buttons::padLeft);
    });
}

} // namespace

/* --- World::slowDown ------------------------------------------------------------------------- */

TEST(slowMotionLastsAsLongAsItIsAskedFor) {
    const SpeedGame game;
    test::onFrame = [] {
        World::slowDown(0.5F);
        World::slowDown(0.25F);
        World::slowDown(0.75F);
    };
    test::frames(3);
    CHECK_EQUAL(SpeedGame::speed, 0.25F);
    test::onFrame = [] { World::slowDown(0.0F); };
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, World::slowest);
    test::onFrame = nullptr;
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

TEST(theGameKeepsItsOwnSlowMotion) {
    const SpeedGame game;
    SpeedGame::speed = 0.3F;
    test::frames(3);
    CHECK_EQUAL(SpeedGame::speed, 0.3F);
    SpeedGame::openWheel();
    CHECK(SpeedGame::standsStill());
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.3F);

    test::onFrame = [] { World::slowDown(0.5F); };
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.3F); /* slower than what is asked for */
    SpeedGame::speed = 1.0F;             /* it ends while the menu has its own */
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.5F);
    test::onFrame = nullptr;
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

TEST(anotherBuildGetsTheGameAtItsOwnSpeed) {
    const SpeedGame game;
    test::onFrame = [] { World::slowDown(0.5F); };
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.5F);
    test::game.host.shared->leave.isAsked = 1;
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

/* --- The wheel and "Add to" ------------------------------------------------------------------ */

TEST(theGameStandsStillBehindTheWheel) {
    endsWith(SpeedGame::openWheel, [] { test::frame(); });
    endsWith(SpeedGame::openWheel, [] { test::frame(buttons::padLeft | buttons::circle); });
    endsWithTheGame(SpeedGame::openWheel);
}

TEST(theGameStandsStillBehindAddTo) {
    endsWith(SpeedGame::openAddTo, [] { test::press(buttons::circle); });
    endsWith(SpeedGame::openAddTo, [] { test::press(test::openCombo); });
    endsWithTheGame(SpeedGame::openAddTo);
}

TEST(slowMotionGoesOnAfterTheWheel) {
    const SpeedGame game;
    test::onFrame = [] { World::slowDown(0.5F); };
    test::frame();
    SpeedGame::openWheel();
    CHECK(SpeedGame::standsStill());
    test::frame();
    CHECK_EQUAL(SpeedGame::speed, 0.5F);
}

TEST(theGameStandsStillAgainAfterThePauseMenu) {
    const SpeedGame game;
    SpeedGame::openAddTo();
    test::game.clock += pause;
    ol_core_pad(0, 0, 0, 0, 0, 0);
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
    test::frames(2);
    CHECK(test::shows(">Add to: Flag<"));
    CHECK(SpeedGame::standsStill());
    test::press(buttons::circle);
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
}

TEST(theGameStandsStillUntilTheRowIsPlaced) {
    const SpeedGame game;
    SpeedGame::openAddTo();
    CHECK(test::choose("Hotkey"));
    test::frame();
    CHECK(test::shows(">Hotkey: Flag<"));
    CHECK(SpeedGame::standsStill());
    CHECK(test::choose("D-pad Up"));
    test::frame();
    CHECK(test::shows(">Add to: Flag<"));

    CHECK(test::choose("Quick wheel"));
    CHECK(isArrangingWheel());
    CHECK(SpeedGame::standsStill());
    test::press(buttons::cross);
    test::frame();
    CHECK(test::shows(">Add to: Flag<"));
    CHECK(SpeedGame::standsStill());
    test::press(buttons::circle);
    CHECK_EQUAL(SpeedGame::speed, 1.0F);
    test::frame();
    CHECK(test::shows(">Inner Page<"));
}

/* --- The window ------------------------------------------------------------------------------ */

TEST(addToIsInTheMiddleOfTheScreen) {
    for (const char *settings : {"", "menu_style=1\n", "anchor=2\noffset_y=1200\n"}) {
        const SpeedGame game(settings);
        SpeedGame::openAddTo();
        const View &view = shownView();
        const Box frame = Panel(view.theme, view.rowCount).frame;
        CHECK(view.isWindow);
        CHECK_EQUAL(view.rowCount, 4);
        CHECK_EQUAL(view.categoryCount, 0);
        CHECK_EQUAL(std::string(view.before), "");
        CHECK(std::abs((frame.x + frame.right()) - stageWidth) <= 2.0F);
        CHECK(std::abs((frame.y + frame.bottom()) - stageHeight) <= 2.0F);
        CHECK(!test::shows(">Inner Page<"));

        CHECK(test::choose("Hotkey"));
        test::frame();
        CHECK_EQUAL(shownView().rowCount, 12); /* also where the menu has less room */
        test::press(buttons::circle);
        test::press(buttons::circle);
        test::frame();
        CHECK(!shownView().isWindow);
        CHECK(test::shows(">Inner Page<"));
    }
}

TEST(aWindowFitsTheScreen) {
    test::startWithoutHud();
    config.theme.scale = layout::scale.max;
    config.theme.row = layout::row.max;
    const int32_t rows = Panel::fittingRows(windowTheme(config.theme, mostRows));
    CHECK(rows < mostRows);
    const Box frame = Panel(windowTheme(config.theme, rows), rows).frame;
    CHECK(frame.y >= 108.0F);
    CHECK(frame.bottom() <= 2052.0F);
}
