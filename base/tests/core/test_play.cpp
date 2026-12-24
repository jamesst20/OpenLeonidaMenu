#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"
#include "menu.hpp"

using namespace ol;

namespace {

void startLoading() {
    test::game.loading = 2;
    test::game.focus = 2;
    test::frame();
}

} // namespace

TEST(waitsThroughTheFlyover) {
    test::start();
    test::onFrame = [] {
        const TextSpan spans[] = {{.text = "playing", .size = 20, .color = 0xFFFFFF}};
        showOverlayText({.x = 0.0F, .y = 0.0F, .width = 100.0F, .height = 20.0F}, spans);
    };
    startLoading();
    test::game.loading = 0;
    test::frames(200);
    CHECK(!isInPlay());
    CHECK_EQUAL(fakeGfx.text, "");
    CHECK_EQUAL(test::frame(test::openCombo), 0);

    test::game.focus = 0;
    test::frames(4);
    test::game.warp = 2;
    test::frames(60);
    CHECK(!isInPlay());

    test::game.warp = 0;
    test::frames(40);
    CHECK(isInPlay());
    CHECK(test::shows("playing"));
    test::onFrame = nullptr;
}

TEST(scriptsDoNotInterruptPlay) {
    test::start();
    test::game.focus = 1;
    test::game.warp = 1;
    test::frames(5);
    CHECK(isInPlay());
}

TEST(loadingASaveClosesTheMenu) {
    test::start();
    test::press(test::openCombo);
    CHECK(test::shows("Main Page"));
    startLoading();
    CHECK(!isInPlay());
    CHECK_EQUAL(test::frame(buttons::cross), 0);

    test::game.loading = 0;
    test::game.focus = 0;
    test::frames(40);
    CHECK(isInPlay());
    test::game.player = nullptr;
    test::frame();
    CHECK(!isInPlay());
}

TEST(greetsOnceWithTheChosenCombo) {
    test::start("open_left=6\nopen_right=1");
    void *const helpManager = test::game.helpManager;
    test::game.helpManager = nullptr;
    test::frames(3);
    CHECK_EQUAL(test::game.helpCalls, 0);

    test::game.helpManager = helpManager;
    test::frames(3);
    CHECK_EQUAL(test::game.helpCalls, 1);
    CHECK(test::game.help.find("~INPUT_SCRIPT_RB~ + ~INPUT_SCRIPT_LS~ to open") != std::string::npos);

    startLoading();
    test::game.loading = 0;
    test::game.focus = 0;
    test::frames(60);
    CHECK_EQUAL(test::game.helpCalls, 1);
}

TEST(doesNotAddAHelpTextThatIsOnTheScreen) {
    test::start();
    CHECK(showHelp("No room."));
    CHECK(showHelp("No room."));
    CHECK_EQUAL(test::game.helpCalls, 1);
    CHECK(showHelp("Saved."));
    CHECK_EQUAL(test::game.helpCalls, 2);
    test::game.clock += 11'000'000;
    CHECK(showHelp("Saved."));
    CHECK_EQUAL(test::game.helpCalls, 3);
}
