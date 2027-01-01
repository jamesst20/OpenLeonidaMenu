#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/controls.hpp"
#include "core/external_pad.hpp"
#include "core/host.hpp"

#include <algorithm>
#include <span>
#include <string_view>

using namespace ol;

TEST(loadsSavedSettings) {
    test::start("max_options=6\ntheme=Blue\n");
    CHECK_EQUAL(config.theme.rows, 6);
    CHECK_EQUAL(config.theme.accent, 2);
}

TEST(theTickRunsOncePerFrame) {
    test::start();
    ol_core_tick();
    ol_core_tick();
    CHECK_EQUAL(frameNumber(), 1);
    test::game.frameIndex++;
    ol_core_tick();
    CHECK_EQUAL(frameNumber(), 2);
}

TEST(seesTheFrameAfterOneWithoutATick) {
    test::start();
    ol_core_tick();
    test::game.frameIndex += 2;
    ol_core_tick();
    CHECK_EQUAL(frameNumber(), 2);
}

TEST(opensAndCloses) {
    test::start();
    test::frame();
    CHECK_EQUAL(test::frame(test::openCombo), test::openCombo);
    CHECK(isMenuOpen());
    test::frame();
    CHECK(test::shows("Main Page"));

    test::frame(buttons::circle);
    CHECK(!isMenuOpen());
    CHECK_EQUAL(test::game.saves, 0);
}

TEST(tellsWhichRowIsSelected) {
    test::start();
    test::frame();
    CHECK(selectedItem() == nullptr);
    test::openMenu();
    const Item *const first = selectedItem();
    CHECK(first != nullptr);
    test::frame(buttons::padDown);
    CHECK(selectedItem() != nullptr);
    CHECK(selectedItem() != first);
    test::frame();
    test::frame(buttons::circle);
    CHECK(selectedItem() == nullptr);
}

TEST(tellsWhetherAPageIsOpen) {
    test::start();
    const Page &first = menuDefinition.firstPage;
    test::openMenu();
    CHECK(isPageOpen(first));
    const Page *below = nullptr;
    for (const Item &item : first.items) {
        if (!below && item.kind() == ItemKind::Submenu) {
            CHECK(test::choose(item.label()));
            below = &item.page();
        }
    }
    CHECK(isPageOpen(*below));
    CHECK(isPageOpen(first));
    test::press(test::openCombo);
    CHECK(!isPageOpen(*below));
    CHECK(!isPageOpen(first));
    test::openMenu();
    CHECK(isPageOpen(*below));
    test::press(buttons::circle);
    CHECK(!isPageOpen(*below));
    CHECK(isPageOpen(first));
}

TEST(hidesOnlyTheButtonsItUses) {
    constexpr uint32_t driving =
        buttons::r2 | buttons::l2 | buttons::square | buttons::triangle | buttons::l1 | buttons::r1 | buttons::l3;
    test::start();
    CHECK_EQUAL(test::frame(driving | buttons::cross), 0);

    test::openMenu();
    const uint32_t hidden = test::frame(driving);
    CHECK_EQUAL(hidden & driving, 0);
    CHECK((hidden & buttons::cross) != 0);
    CHECK((hidden & buttons::circle) != 0);
    CHECK((hidden & buttons::padUp) != 0);
}

TEST(hidesTheClosingPressUntilRelease) {
    test::start();
    test::openMenu();
    test::frame(buttons::circle);
    CHECK(!isMenuOpen());
    CHECK_EQUAL(test::frame(buttons::circle | buttons::r2), buttons::circle);
    test::frame();
    CHECK_EQUAL(test::frame(buttons::circle), 0);
}

TEST(hidesAButtonWhileAnotherIsHeld) {
    test::start();
    test::frame();
    hideWhileHeld(buttons::r3, buttons::padUp);
    CHECK_EQUAL(test::frame(buttons::padUp), 0);
    test::frame();
    CHECK_EQUAL(test::frame(buttons::r3 | buttons::padUp), buttons::padUp);
    CHECK(padInput().isPressed(buttons::padUp));
    CHECK_EQUAL(test::frame(buttons::padUp), buttons::padUp); /* until it is released */
    test::frame();
    CHECK_EQUAL(test::frame(buttons::padUp), 0);

    hideWhileHeld(0, 0);
    test::frame();
    CHECK_EQUAL(test::frame(buttons::r3 | buttons::padUp), 0);
}

TEST(aFeatureKeepsItsButtonsFromTheGame) {
    test::start();
    test::onFrame = [] {
        hideButtons(buttons::l1);
        hideButtons(buttons::r1);
    };
    test::frame();
    CHECK_EQUAL(test::frame(buttons::l1 | buttons::r1 | buttons::r2), buttons::l1 | buttons::r1);
    CHECK(padInput().isHeld(buttons::l1));

    test::onFrame = nullptr;
    test::frame(buttons::l1);
    CHECK_EQUAL(test::frame(buttons::l1), buttons::l1); /* until it is released */
    test::frame();
    CHECK_EQUAL(test::frame(buttons::l1), 0);
}

TEST(aFeatureGivesAHiddenButtonBackWhileItIsHeld) {
    test::start();
    test::onFrame = [] { hideButtons(buttons::l1); };
    test::frame();
    CHECK_EQUAL(test::frame(buttons::l1), buttons::l1);
    test::onFrame = [] { returnButtons(buttons::l1); };
    test::frame(buttons::l1);
    CHECK_EQUAL(test::frame(buttons::l1), 0U);
    test::onFrame = [] { /* another feature needs it */
                         returnButtons(buttons::l1);
                         hideButtons(buttons::l1);
    };
    test::frame(buttons::l1);
    CHECK_EQUAL(test::frame(buttons::l1), buttons::l1);
    test::onFrame = nullptr;
}

TEST(theGameGetsItsButtonsBackWithoutFrames) {
    test::start();
    test::onFrame = [] { hideButtons(buttons::l1); };
    test::frame();
    PadAnswer answer = {};
    for (int32_t i = 0; i < 61; i++) {
        answer = ol_core_pad(0, 0, 0, 0, 0, 0);
    }
    answer = ol_core_pad(buttons::l1, 0, 0, 0, 0, 0);
    CHECK_EQUAL(answer.hidden, 0);
    test::onFrame = nullptr;
}

TEST(savesChangesOnClose) {
    test::start("max_options=6\n");
    test::openMenu();
    test::press(buttons::cross);
    test::press(buttons::padDown);
    test::press(buttons::padRight);
    CHECK_EQUAL(test::game.saves, 0);
    test::press(test::openCombo);
    CHECK_EQUAL(test::game.saves, 1);
    CHECK(test::game.saved.find("max_options=6\n") != std::string::npos);
    CHECK(test::game.saved.find("speed=4\n") != std::string::npos);

    test::press(test::openCombo);
    test::press(test::openCombo);
    CHECK_EQUAL(test::game.saves, 1);
}

TEST(savesWhatChangedWithoutTheMenu) {
    constexpr int32_t enough = 300;
    test::start();
    test::frames(enough);
    CHECK_EQUAL(test::game.saves, 0);
    test::speed = 7;
    test::frames(enough);
    CHECK_EQUAL(test::game.saves, 1);
    CHECK(test::game.saved.find("speed=7\n") != std::string::npos);
    test::frames(enough);
    CHECK_EQUAL(test::game.saves, 1);

    /* Not while the user is still at it. */
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Speed"));
    for (int32_t i = 0; i < enough; i++) {
        test::frame(buttons::padRight);
    }
    CHECK(test::speed != 7);
    CHECK_EQUAL(test::game.saves, 1);
    test::frames(enough);
    CHECK_EQUAL(test::game.saves, 2);
}

TEST(rowsCanBeChosenByLabel) {
    test::start();
    CHECK(!test::select("Scale"));
    test::openMenu();
    CHECK(!test::select("Nothing"));
    CHECK(test::choose("Inner"));
    CHECK(test::select("Speed"));
    CHECK(test::shows(">2/2<"));
}

TEST(aTapBetweenFramesCounts) {
    test::start();
    test::openMenu();
    ol_core_pad(buttons::cross, 0, 0, 0, 0, 0);
    ol_core_pad(0, 0, 0, 0, 0, 0);
    test::game.frameIndex++;
    ol_core_tick();
    test::frame();
    CHECK(test::shows("Inner Page"));
}

/* One for each user who is signed in. */
TEST(aRestingControllerDoesNotGetInTheWay) {
    constexpr int32_t resting = 7;
    test::start();
    test::frame();
    ol_core_pad(test::openCombo, 0, 0, 0, 0, 0);
    const PadAnswer answer = ol_core_pad(0, 0, 0, 3, 0, resting);
    CHECK_EQUAL(answer.hidden, 0U);
    CHECK_EQUAL(static_cast<int32_t>(answer.rightX), 131);
    test::game.frameIndex++;
    ol_core_tick();
    CHECK(isMenuOpen());
}

TEST(theMenuListensToTheControllerInUse) {
    constexpr int32_t other = 7;
    test::start();
    test::openMenu();
    ol_core_pad(buttons::padDown, 0, 0, 0, 0, 0);
    CHECK_EQUAL(ol_core_pad(buttons::cross, 0, 0, 0, 0, other).hidden, 0U); /* the first one is not done yet */
    ol_core_pad(0, 0, 0, 0, 0, 0);
    CHECK((ol_core_pad(buttons::cross, 0, 0, 0, 0, other).hidden & buttons::cross) != 0);
    CHECK_EQUAL(ol_core_pad(0, 100, 0, 0, 0, 0).hidden, 0U);
}

TEST(anotherControllerTakesOverWhenTheFirstIsGone) {
    constexpr int32_t other = 7;
    test::start();
    test::openMenu();
    ol_core_pad(buttons::padDown, 0, 0, 0, 0, 0);
    for (int32_t i = 0; i < 120; i++) {
        CHECK_EQUAL(ol_core_pad(buttons::cross, 0, 0, 0, 0, other).hidden, 0U);
    }
    CHECK((ol_core_pad(buttons::cross, 0, 0, 0, 0, other).hidden & buttons::cross) != 0);
}

TEST(theLogTellsHowFarTheButtonsGet) {
    const auto hasLine = [](std::string_view line) {
        const SharedBlock &shared = *host()->shared;
        return std::ranges::any_of(std::span(shared.logLines, shared.logTail),
                                   [line](const char *logged) { return logged == line; });
    };
    test::start();
    ol_core_pad(0, 0, 0, 0, 0, 0);
    CHECK(hasLine("[ol] controller read"));
    CHECK(!hasLine("[ol] the buttons that open the menu were pressed"));
    test::frame(openComboButtons());
    CHECK(hasLine("[ol] the buttons that open the menu were pressed"));
    CHECK(hasLine("[ol] menu opened"));
}

TEST(theSticksReachTheMenu) {
    test::start();
    ol_core_pad(0, 1, -2, 127, -128, 0);
    test::game.frameIndex++;
    ol_core_tick();
    CHECK_EQUAL(padInput().leftStick.x, 1);
    CHECK_EQUAL(padInput().leftStick.y, -2);
    CHECK_EQUAL(padInput().rightStick.x, 127);
    CHECK_EQUAL(padInput().rightStick.y, -128);
}

TEST(theGameSeesTheWholeStick) {
    test::start();
    for (const int8_t way : {-128, -127, -1, 0, 1, 127}) {
        const PadAnswer answer = ol_core_pad(0, 0, 0, way, static_cast<int8_t>(-1 - way), 0);
        CHECK_EQUAL(answer.rightX, way + 128);
        CHECK_EQUAL(answer.rightY, 127 - way);
    }
}

TEST(aSlowedStickGoesTheSameWay) {
    test::start();
    test::game.rightStick = {.x = 90, .y = -120};
    test::onFrame = [] { slowRightStick(0.5F); };
    test::frame();
    test::frame();
    CHECK_EQUAL(test::game.seenStick.x, 57);
    CHECK_EQUAL(test::game.seenStick.y, -76);
    CHECK_EQUAL(padInput().rightStick.x, 90);

    test::game.rightStick = {.x = 24, .y = -32}; /* a small movement */
    test::frame();
    CHECK_EQUAL(test::game.seenStick.x, 24);
    CHECK_EQUAL(test::game.seenStick.y, -32);

    PadAnswer answer = {};
    for (int32_t i = 0; i < 61; i++) { /* the game loads, without frames */
        answer = ol_core_pad(0, 0, 0, 90, -120, 0);
    }
    CHECK_EQUAL(answer.rightX, 90 + 128);

    test::onFrame = nullptr;
    test::game.rightStick = {.x = 90, .y = -120};
    test::frame();
    test::frame();
    CHECK_EQUAL(test::game.seenStick.x, 90);
    CHECK_EQUAL(test::game.seenStick.y, -120);
}

TEST(aFeatureDoesNotSeeTheButtonsOfTheOpenMenu) {
    static uint32_t seen;
    test::start();
    test::onFrame = [] { seen |= padInput().held | padInput().pressed; };
    test::press(buttons::cross | buttons::l2);
    CHECK_EQUAL(seen, buttons::cross | buttons::l2);
    test::openMenu();
    seen = 0;
    test::press(buttons::padDown);
    test::press(buttons::cross | buttons::l2);
    CHECK_EQUAL(seen, buttons::l2);
    test::onFrame = nullptr;
}

TEST(theGameSeesAPretendedStick) {
    test::start();
    test::game.rightStick = {.x = 5, .y = 90};
    test::onFrame = [] { pretendRightStick({.x = 60}); };
    test::frame();
    test::frame();
    CHECK_EQUAL(test::game.seenStick.x, 60);
    CHECK_EQUAL(test::game.seenStick.y, 0);
    CHECK_EQUAL(padInput().rightStick.y, 90);

    test::onFrame = nullptr;
    test::frame();
    test::frame();
    CHECK_EQUAL(test::game.seenStick.x, 5);
    CHECK_EQUAL(test::game.seenStick.y, 90);
}

TEST(aFeatureTakesTheWholeController) {
    static Input taken;
    static Input left;
    test::start();
    test::game.leftStick = {.x = 100, .y = -100};
    test::game.rightStick = {.x = 90};
    test::onFrame = [] {
        left = padInput();
        taken = takeController();
        CHECK_EQUAL(padInput().held, 0);
    };
    test::frame();
    const uint32_t hidden = test::frame(buttons::r2 | buttons::cross | buttons::options);
    CHECK_EQUAL(hidden & (buttons::r2 | buttons::cross | buttons::options), buttons::r2 | buttons::cross);
    CHECK_EQUAL(test::game.seenLeftStick.x, 0);
    CHECK_EQUAL(test::game.seenLeftStick.y, 0);
    CHECK_EQUAL(test::game.seenStick.x, 0);
    CHECK_EQUAL(taken.leftStick.x, 100);
    CHECK_EQUAL(taken.rightStick.x, 90);
    CHECK(taken.isPressed(buttons::cross));
    CHECK_EQUAL(left.held, 0); /* also before it is taken again */
    CHECK_EQUAL(left.leftStick.x, 0);

    test::openMenu(); /* which still gets its buttons */
    CHECK(isMenuOpen());
    test::frame(buttons::padDown);
    CHECK(!taken.isHeld(buttons::padDown));
    test::press(test::openCombo);

    PadAnswer answer = {};
    for (int32_t i = 0; i < 61; i++) { /* the game loads, without frames */
        answer = ol_core_pad(0, 100, 0, 90, 0, 0);
    }
    CHECK_EQUAL(answer.leftX, 100 + 128);
    CHECK_EQUAL(answer.rightX, 90 + 128);

    test::onFrame = nullptr;
    test::frames(2);
    CHECK_EQUAL(test::game.seenLeftStick.x, 100);
    CHECK_EQUAL(test::game.seenStick.x, 90);
    CHECK_EQUAL(padInput().leftStick.x, 100);
    test::game.leftStick = {};
    test::game.rightStick = {};
}

TEST(aHiddenTriggerIsNotPulled) {
    constexpr int32_t ours = 0;
    constexpr int32_t other = 7;
    const auto read = [](int32_t id) {
        GamePad pad = {.buttons = buttons::l2 | buttons::r2, .l2 = 200, .r2 = 255, .isConnected = true};
        ol_core_external_pad(&pad, id);
        return pad;
    };
    test::start();
    test::onFrame = [] { hideButtons(buttons::r2); };
    test::frame();
    CHECK_EQUAL(static_cast<int32_t>(read(ours).r2), 0);
    CHECK_EQUAL(static_cast<int32_t>(read(ours).l2), 200);
    CHECK_EQUAL(static_cast<int32_t>(read(other).r2), 255);

    test::onFrame = nullptr;
    test::frame(buttons::r2);
    test::frame(buttons::r2);
    CHECK_EQUAL(static_cast<int32_t>(read(ours).r2), 0); /* until it is released */
    test::frame();
    CHECK_EQUAL(static_cast<int32_t>(read(ours).r2), 255);
}

TEST(aTickInsideATickIsIgnored) {
    static uint32_t framesInside;
    test::start();
    test::game.onHelp = [] {
        test::game.frameIndex++;
        ol_core_tick();
        framesInside = frameNumber();
    };
    test::frame();
    CHECK_EQUAL(test::game.helpCalls, 1);
    CHECK_EQUAL(frameNumber(), 1);
    CHECK_EQUAL(framesInside, 1);
}

TEST(callsANative) {
    test::start();
    const auto player = natives::playerHandle.call<Entity>(7, 1.5F);
    CHECK_EQUAL(fake::playerHandleCalls.size(), 1);
    const fake::Call &call = fake::playerHandleCalls.at(0);
    CHECK_EQUAL(call.args.size(), 2);
    CHECK_EQUAL(call.args[0].i, 7);
    CHECK_EQUAL(call.args[1].f, 1.5F);
    CHECK(call.hadEmptyResult);
    CHECK(player == Entity(fake::player));
}

TEST(anUnknownNativeIsNotCalled) {
    test::start();
    test::remove(natives::playerHandle);
    CHECK(!natives::playerHandle.call<Handle>());
    CHECK(!NativeId{}.call<bool>());
    CHECK(fake::playerHandleCalls.empty());
}

TEST(dropsArgumentsPastTheLimit) {
    test::start();
    NativeCall call;
    for (int32_t i = 0; i < NativeCall::maxArguments; i++) {
        call.push(Handle{.lo = 1, .hi = 2});
    }
    call.run(natives::playerHandle.handler());
    CHECK_EQUAL(fake::playerHandleCalls.at(0).args.size(), NativeCall::maxArguments);
}

TEST(findsThePlayer) {
    test::start();
    const Vec3 position = Player::current().position();
    CHECK_EQUAL(position.x, fake::playerPosition.x);
    CHECK_EQUAL(position.z, fake::playerPosition.z);
}

TEST(changedValuesShowAtOnce) {
    test::start();
    test::openMenu();
    test::press(buttons::padDown);
    test::press(buttons::padRight);
    CHECK_EQUAL(config.theme.scale, 120);
    CHECK(test::shows(">120%<"));
    CHECK(test::shows(">2/13<"));
}

TEST(theLayoutStaysOnTheScreen) {
    test::start();
    config.theme.offsetX = 1600;
    test::frame();
    CHECK_EQUAL(config.theme.offsetX, 39);
}

TEST(theMenuNeedsTheHud) {
    test::start("max_options=6\n");
    test::openMenu();
    CHECK(test::shows("Main Page"));
    config.theme.rows = 7;

    test::game.isHudVisible = false;
    test::frames(40);
    CHECK_EQUAL(test::game.saves, 1);

    /* The combo does nothing while the menu could not be seen, and the game keeps its input. */
    CHECK_EQUAL(test::frame(test::openCombo), 0);
    CHECK_EQUAL(test::frame(buttons::cross), 0);

    test::game.isHudVisible = true;
    test::frame();
    CHECK(!test::shows("Main Page"));
    test::openMenu();
    CHECK(test::shows("Main Page"));
}

TEST(theGreetingNamesTheMenuAndItsVersion) {
    test::start();
    test::frame();
    const std::string name = std::string(version::menuName) + "~s~ v" + version::menu + " loaded";
    CHECK(test::game.help.find(name) != std::string::npos);
}

TEST(tellsWhatTheButtonsDo) {
    test::start("button_hints=1\n");
    test::openMenu();
    CHECK(fakeGfx.buttonIcons == std::vector<int32_t>({30, 31})); /* Cross and Circle */
    CHECK(!test::shows("Cross"));
    CHECK(test::shows(">Open<"));
    CHECK(test::shows(">Close<"));
    CHECK(!test::shows(">Change<"));
    CHECK(!test::shows(">Search<")); /* there is no keyboard */

    CHECK(test::choose("Inner"));
    CHECK(test::shows(">Switch<"));
    CHECK(test::shows(">Back<"));
    CHECK(!test::shows(">Reset<"));
    CHECK(test::select("Speed"));
    CHECK(test::shows(">Change<"));
    CHECK(test::shows(">Reset<"));

    config.theme.hints = static_cast<int32_t>(HintPlace::Off);
    test::frames(2);
    CHECK(!test::shows(">Back<"));
}

TEST(buttonsHaveNamesWithoutTheirPictures) {
    test::start("button_hints=1\nmenu_style=1\n");
    fakeGfx.hasButtonIcons = false;
    test::openMenu();
    CHECK(test::shows(">Cross<"));
    CHECK(test::shows(">Circle<"));
    CHECK(test::shows(">L1<"));
    CHECK(test::shows(">R1<"));
}

TEST(textsHaveTheColorsAndFontsOfTheTheme) {
    test::start("button_hints=0\n");
    test::openMenu();
    CHECK(test::shows(R"(face="$font30")"));
    CHECK(!test::shows(R"(face="$font22")"));
    CHECK(!test::shows("#123456"));

    config.theme.titleFont = static_cast<int32_t>(TextFont::Machine) + 1; /* after that of the theme */
    config.theme.rowFont = static_cast<int32_t>(TextFont::Book) + 1;
    config.theme.colors[static_cast<int32_t>(ColoredPart::RowText)] = 0x123456;
    test::frames(2);
    CHECK(test::shows(R"(face="$font22")"));
    CHECK(test::shows(R"(face="$font21")"));
    CHECK(test::shows(R"(color="#123456")"));
}

TEST(theFirstPageCanStayBesideTheOthers) {
    test::start("menu_style=1\n");
    test::openMenu();
    CHECK(test::shows(">Categories<"));
    CHECK(test::shows(">Inner<"));
    CHECK(test::shows(">Speed<"));

    config.theme.style = static_cast<int32_t>(MenuStyle::Classic);
    test::frames(2);
    CHECK(!test::shows(">Categories"));
    CHECK(test::shows(">Speed<"));
}

TEST(thePauseMenuGetsTheButtons) {
    constexpr uint64_t second = 1'000'000;
    test::start();
    test::openMenu();
    CHECK(test::shows("Main Page"));

    test::game.clock += second; /* no ticks meanwhile */
    CHECK_EQUAL(ol_core_pad(buttons::circle, 0, 0, 0, 0, 0).hidden, 0);
    CHECK_EQUAL(ol_core_pad(buttons::padDown, 0, 0, 0, 0, 0).hidden, 0);
    CHECK_EQUAL(ol_core_pad(0, 0, 0, 0, 0, 0).hidden, 0);
    test::game.hud->render(1);
    CHECK(!test::shows("Main Page"));

    test::frames(2);
    CHECK(isMenuOpen()); /* it did not see the presses */
    CHECK(test::shows("Main Page"));
    CHECK((test::frame(buttons::circle) & buttons::circle) != 0);
    CHECK(!isMenuOpen());
}

TEST(aFeatureClosesThePageItIsOn) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::shows(">Inner Page<"));
    test::onFrame = closePage;
    test::frame();
    test::onFrame = nullptr;
    test::frame();
    CHECK(test::shows(">Main Page<"));
    test::onFrame = closePage; /* the first page stays */
    test::frame();
    test::onFrame = nullptr;
    test::frame();
    CHECK(test::shows(">Main Page<"));
}

TEST(aFeatureClosesTheMenu) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Inner"));
    test::onFrame = closeMenu;
    test::frame();
    test::onFrame = nullptr;
    test::frame();
    CHECK(!isMenuOpen());
    test::openMenu();
    test::frames(2);
    CHECK(isMenuOpen());
}

TEST(aFeatureClosesAPageFromTheOnesBelowIt) {
    test::start();
    test::openMenu();
    static const Page *garage;
    CHECK(test::select("Garage"));
    garage = &selectedItem()->page();
    test::press(buttons::cross);
    CHECK(test::choose("Fast (2)"));
    CHECK(isPageOpen(*garage));
    test::onFrame = [] { closePage(*garage); };
    test::frame();
    test::frame(); /* it is not open any more, so nothing happens */
    test::onFrame = nullptr;
    test::frame();
    CHECK(test::shows(">Main Page<"));
    CHECK_EQUAL(selectedItem()->label(), "Garage");
}
