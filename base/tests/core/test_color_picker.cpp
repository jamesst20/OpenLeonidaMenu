#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/api_box.hpp"
#include "core/color_picker.hpp"
#include "core/color_picker_view.hpp"
#include "core/shortcuts.hpp"
#include "core/used_last.hpp"
#include "ol/color.hpp"

using namespace ol;

namespace {

constexpr uint32_t orange = 0xFF8000; /* the lamp at first */

void openPicker(const char *row = "Lamp", const char *settings = nullptr) {
    test::start(settings);
    test::lampChanges = 0;
    test::openMenu();
    CHECK(test::choose("Lamps"));
    CHECK(test::choose(row));
    CHECK(isPickingColor());
    test::frame(); /* the stick is in the middle */
}

void hold(uint32_t buttons, int32_t frames) {
    for (int32_t i = 0; i < frames; i++) {
        test::frame(buttons);
    }
}

void pushStick(const Stick &stick, int32_t frames) {
    test::game.leftStick = stick;
    test::frames(frames);
    test::game.leftStick = {};
    test::frame();
}

ColorPickerView shown() {
    ColorPickerView view = {};
    fillColorPicker(view);
    return view;
}

bool isNear(float a, float b) {
    const float difference = a - b;
    return difference < 0.001F && difference > -0.001F;
}

/* In the settings, which leave out what is as at first. */
uint32_t savedLamp() {
    const std::string key = "lamp=";
    const size_t place = test::game.saved.find(key);
    uint32_t color = orange;
    if (place != std::string::npos) {
        parseColor(test::game.saved.c_str() + place + key.size(), 7, color);
    }
    return color;
}

ApiBox &box() {
    return test::game.host.shared->api;
}

uint32_t setLamp(uint32_t color, ApiBox::Value kind = ApiBox::Value::Color, const char *row = "lamp") {
    box().request = {.number = box().asked + 1, .call = ApiBox::Call::Set, .kind = kind};
    box().request.value = color;
    copyText(box().request.path, "lamps");
    copyText(box().request.row, row);
    box().asked = box().asked + 1;
    test::frame();
    return box().status;
}

} // namespace

/* --- Colors ---------------------------------------------------------------------------------- */

TEST(everyColorComesBackAsItWas) {
    constexpr uint32_t step = 5; /* also reaches 255 */
    int32_t wrong = 0;
    for (uint32_t red = 0; red <= 255; red += step) {
        for (uint32_t green = 0; green <= 255; green += step) {
            for (uint32_t blue = 0; blue <= 255; blue += step) {
                wrong += rgbOf(hsvOf(rgb(red, green, blue))) != rgb(red, green, blue) ? 1 : 0;
            }
        }
    }
    for (uint32_t color = 0; color <= 0xFFFFFF; color += 251) {
        wrong += rgbOf(hsvOf(color)) != color ? 1 : 0;
    }
    CHECK_EQUAL(wrong, 0);
}

TEST(aHueGoesAround) {
    CHECK_EQUAL(wrapHue(-1.0F), 359.0F);
    CHECK_EQUAL(wrapHue(360.0F), 0.0F);
    CHECK_EQUAL(rgbOf(Hsv{.hue = 120.0F, .saturation = 1.0F, .value = 1.0F}), 0x00FF00U);
    CHECK_EQUAL(rgbOf(Hsv{.hue = 300.0F, .saturation = 1.0F, .value = 1.0F}), 0xFF00FFU);
    CHECK_EQUAL(rgbOf(Hsv{.hue = -60.0F, .saturation = 1.0F, .value = 1.0F}), 0xFF00FFU);
    CHECK_EQUAL(hsvOf(0x808080).saturation, 0.0F);
}

/* --- Moving ---------------------------------------------------------------------------------- */

TEST(aShortPressIsOneSmallStep) {
    openPicker();
    CHECK(isNear(shown().x, 1.0F));
    CHECK(isNear(shown().y, 0.0F));
    test::press(buttons::padLeft);
    CHECK(isNear(shown().x, 0.99F));
    CHECK_EQUAL(test::lamp, 0xFF8103U);
    test::press(buttons::padDown);
    CHECK(isNear(shown().y, 0.01F));
    test::press(buttons::padUp);
    test::press(buttons::padRight);
    CHECK_EQUAL(test::lamp, orange);
}

TEST(aHeldButtonGoesOnToTheEdge) {
    openPicker();
    hold(buttons::padLeft, 200);
    CHECK_EQUAL(shown().x, 0.0F);
    CHECK_EQUAL(test::lamp, 0xFFFFFFU);
    hold(buttons::padDown, 200);
    CHECK_EQUAL(shown().y, 1.0F);
    CHECK_EQUAL(test::lamp, 0U);

    /* Black and white have no hue, but the picker still knows it. */
    hold(buttons::padUp, 200);
    hold(buttons::padRight, 200);
    CHECK_EQUAL(test::lamp, orange);
}

TEST(theStickMovesInTheField) {
    openPicker();
    pushStick({.x = -128, .y = 0}, 10);
    const float reached = shown().x;
    CHECK(reached < 0.95F && reached > 0.5F);
    pushStick({.x = 10, .y = 10}, 60); /* a worn stick */
    CHECK_EQUAL(shown().x, reached);
    pushStick({.x = 127, .y = 127}, 200);
    CHECK_EQUAL(shown().x, 1.0F);
    CHECK_EQUAL(shown().y, 1.0F);
}

TEST(aStickThatSteersThePlayerDoesNotMoveIt) {
    test::start();
    test::openMenu();
    test::choose("Lamps");
    test::game.leftStick = {.x = -128, .y = 0};
    test::choose("Lamp");
    test::frames(30);
    CHECK_EQUAL(test::lamp, orange);
    pushStick({}, 1);
    pushStick({.x = -128, .y = 0}, 10);
    CHECK(test::lamp != orange);
}

TEST(theHueGoesAroundBothEnds) {
    openPicker();
    setLamp(0xFF0000);
    test::frame();
    test::press(buttons::l1);
    CHECK(isNear(shown().hue, 359.0F / 360.0F));
    CHECK_EQUAL(test::lamp, 0xFF0004U);
    test::press(buttons::r1);
    CHECK_EQUAL(test::lamp, 0xFF0000U);
    test::press(buttons::r1);
    CHECK_EQUAL(test::lamp, 0xFF0400U);
    hold(buttons::r1, 240); /* faster and faster */
    CHECK_EQUAL(shown().x, 1.0F);
    CHECK_EQUAL(shown().y, 0.0F);
}

TEST(theGameDoesNotSeeTheLeftStick) {
    openPicker();
    test::game.leftStick = {.x = 100, .y = -50};
    test::game.rightStick = {.x = 70, .y = 20};
    const uint32_t hidden = test::frame(buttons::l1);
    CHECK((hidden & buttons::l1) != 0);
    CHECK_EQUAL(test::game.seenLeftStick.x, 0);
    CHECK_EQUAL(test::game.seenLeftStick.y, 0);
    CHECK_EQUAL(test::game.seenStick.x, 70);
    test::press(buttons::circle);
    test::frame();
    CHECK_EQUAL(test::game.seenLeftStick.x, 100);
    CHECK_EQUAL(test::game.seenLeftStick.y, -50);
}

/* --- Keeping and cancelling ------------------------------------------------------------------ */

TEST(crossKeepsTheColor) {
    openPicker();
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(test::lampChanges, 2);
    const uint32_t picked = test::lamp;
    test::press(buttons::cross);
    CHECK(!isPickingColor());
    CHECK(isMenuOpen());
    CHECK_EQUAL(test::lamp, picked);
    CHECK_EQUAL(test::lampChanges, 2);
    test::press(test::openCombo);
    CHECK_EQUAL(savedLamp(), picked);
}

TEST(circlePutsTheOldColorBack) {
    openPicker();
    hold(buttons::padLeft, 40);
    const int32_t changes = test::lampChanges;
    test::press(buttons::circle);
    CHECK(!isPickingColor());
    CHECK(test::shows(">Lamps<")); /* still on its page */
    CHECK_EQUAL(test::lamp, orange);
    CHECK_EQUAL(test::lampChanges, changes + 1);
}

TEST(aRowWithoutAColorGetsNoneBack) {
    openPicker("Paint");
    CHECK_EQUAL(shown().oldColor, noColor);
    test::press(buttons::padRight);
    CHECK(test::paint != noColor);
    test::press(buttons::circle);
    CHECK_EQUAL(test::paint, noColor);
    test::choose("Paint");
    test::press(buttons::cross); /* nothing was picked */
    CHECK_EQUAL(test::paint, noColor);
}

TEST(closingTheMenuPutsTheOldColorBack) {
    openPicker();
    hold(buttons::padLeft, 40);
    test::press(test::openCombo);
    CHECK(!isMenuOpen());
    CHECK(!isPickingColor());
    CHECK_EQUAL(test::lamp, orange);
    CHECK_EQUAL(savedLamp(), orange);
}

TEST(loadingPutsTheOldColorBack) {
    openPicker();
    hold(buttons::padLeft, 40);
    test::game.loading = 1;
    test::frames(3);
    CHECK(!isPickingColor());
    CHECK_EQUAL(test::lamp, orange);
}

TEST(thePlayerThatIsGonePutsTheOldColorBack) {
    openPicker();
    hold(buttons::padLeft, 40);
    test::game.player = nullptr;
    test::frames(3);
    CHECK(!isPickingColor());
    CHECK_EQUAL(test::lamp, orange);
}

TEST(anotherBuildPutsTheOldColorBack) {
    openPicker();
    hold(buttons::padLeft, 40);
    test::game.host.shared->leave.isAsked = 1;
    test::frame();
    CHECK(!isPickingColor());
    CHECK_EQUAL(test::lamp, orange);
}

TEST(aNewValueFromOutsideMovesTheMarker) {
    openPicker();
    CHECK_EQUAL(setLamp(0x000080), 200U);
    test::frame();
    CHECK(isNear(shown().hue, 240.0F / 360.0F));
    CHECK(isNear(shown().y, 1.0F - (128.0F / 255.0F)));
    test::press(buttons::circle);
    CHECK_EQUAL(test::lamp, orange);
}

/* --- Typing and colors of before ------------------------------------------------------------- */

TEST(aColorCanBeTyped) {
    openPicker();
    CHECK(!test::shows(">Type<"));
    test::press(buttons::square); /* no keyboard in this version of the game */
    fake::Keyboard::use();
    test::frame();
    CHECK(test::shows(">Type<"));
    test::press(buttons::square);
    CHECK(fake::Keyboard::title == u"Lamp");
    CHECK(fake::Keyboard::start == u"#FF8000");
    fake::Keyboard::confirm("1e5bff");
    CHECK(isPickingColor());
    CHECK_EQUAL(test::lamp, 0x1E5BFFU);
    for (const char *wrong : {"#12345", "#12345G", "blue", "#1234567"}) {
        test::press(buttons::square);
        fake::Keyboard::confirm(wrong);
        CHECK_EQUAL(test::lamp, 0x1E5BFFU);
    }
    test::press(buttons::circle);
    CHECK_EQUAL(test::lamp, orange);
}

TEST(doesNotSaveAColorThatIsNotChosenYet) {
    constexpr int32_t second = 60; /* frames */
    openPicker();
    setLamp(0x112233);
    test::frames(second);
    CHECK_EQUAL(savedLamp(), orange);
    test::press(buttons::cross);
    test::frames(second);
    CHECK_EQUAL(savedLamp(), 0x112233U);
}

TEST(allPickersShareTheRecentColors) {
    openPicker();
    CHECK_EQUAL(shown().recentCount, 0);
    setLamp(0x112233);
    test::press(buttons::cross);
    test::choose("Lamp");
    setLamp(0x445566);
    test::press(buttons::cross);

    test::choose("Paint");
    CHECK_EQUAL(shown().recentCount, 2);
    CHECK_EQUAL(shown().recent[0], 0x445566U); /* the latest */
    CHECK_EQUAL(shown().recentPlace, -1);
    test::press(buttons::triangle);
    test::press(buttons::triangle);
    CHECK_EQUAL(test::paint, 0x112233U);
    test::press(buttons::cross);
    test::choose("Paint");
    CHECK_EQUAL(shown().recentCount, 2);
    CHECK_EQUAL(shown().recent[0], 0x112233U);
    test::press(buttons::circle);
    test::press(test::openCombo);

    const std::string saved = test::game.saved;
    openPicker("Lamp", saved.c_str());
    CHECK_EQUAL(shown().recentCount, 2);
}

TEST(theOldestOfTheRecentColorsGoes) {
    openPicker();
    test::press(buttons::circle);
    for (uint32_t color = 1; color <= mostRecentColors + 2; color++) {
        test::choose("Lamp");
        setLamp(color);
        test::press(buttons::cross);
    }
    test::choose("Lamp");
    CHECK_EQUAL(shown().recentCount, mostRecentColors);
    CHECK_EQUAL(shown().recent[mostRecentColors - 1], 3U);
}

/* --- Rows ------------------------------------------------------------------------------------ */

TEST(aRowShowsItsColor) {
    test::start();
    test::openMenu();
    test::choose("Lamps");
    CHECK_EQUAL(test::selectedSample(), orange);
    CHECK(test::shows(">#FF8000<"));
    CHECK(test::shows(">None<"));
    test::press(buttons::padRight);
    CHECK_EQUAL(test::lamp, orange);
}

TEST(squareGivesTheFirstColorBack) {
    test::start("lamp=#123456\npaint=#123456\n");
    test::openMenu();
    test::choose("Lamps");
    CHECK_EQUAL(test::lamp, 0x123456U);
    test::press(buttons::square);
    CHECK_EQUAL(test::lamp, orange);
    test::select("Paint");
    test::press(buttons::square);
    CHECK_EQUAL(test::paint, noColor);
}

TEST(aRowThatNeedsAColorIsNeverWithout) {
    test::start("lamp=none\n");
    CHECK_EQUAL(test::lamp, orange);
    CHECK_EQUAL(setLamp(noColor), 400U);
    CHECK_EQUAL(setLamp(noColor, ApiBox::Value::Color, "paint"), 200U);
}

TEST(aProgramSetsAColor) {
    test::start();
    CHECK_EQUAL(setLamp(0x1E5BFF), 200U);
    CHECK_EQUAL(test::lamp, 0x1E5BFFU);
    CHECK(std::string(box().answer, box().length).find(R"("kind":"color","label":"Lamp")") != std::string::npos);
    CHECK(std::string(box().answer, box().length).find(R"("value":"#1E5BFF")") != std::string::npos);
    CHECK_EQUAL(setLamp(5, ApiBox::Value::Number), 400U);
    CHECK_EQUAL(setLamp(1, ApiBox::Value::Switch), 400U);
    CHECK_EQUAL(test::lamp, 0x1E5BFFU);
}

TEST(aHotkeyOpensThePicker) {
    constexpr uint32_t hotkey = buttons::r3 | buttons::r1;
    test::useShortcuts(true);
    test::start("hotkey_r1_right=lamps/paint\n");
    test::frame();
    test::frame(hotkey);
    test::frame(hotkey | buttons::padRight);
    test::frame(hotkey);
    test::frames(3);
    CHECK(isMenuOpen());
    CHECK(isPickingColor());
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK(test::paint != noColor);
    CHECK_EQUAL(test::lamp, orange);
    test::useShortcuts(false);
}

/* --- On the screen --------------------------------------------------------------------------- */

TEST(theHintsAreThoseOfThePicker) {
    openPicker();
    test::frame();
    CHECK(test::shows(">Keep<"));
    CHECK(test::shows(">Cancel<"));
    CHECK(test::shows(">Before<"));
    CHECK(test::shows(">Now<"));
    CHECK(!test::shows(">Used before<"));
    test::press(buttons::circle);
    test::frame();
    CHECK(!test::shows(">Now<"));
}

TEST(theFieldIsOnlyDrawnAgainForAnotherHue) {
    openPicker();
    test::frames(60); /* the menu does not move any more */
    const int32_t others = fakeGfx.gradients;
    test::press(buttons::padLeft);
    CHECK_EQUAL(fakeGfx.gradients, others);
    test::frame(buttons::r1);
    CHECK_EQUAL(fakeGfx.gradients, others + 2); /* not the bar */
}

TEST(thePickerStaysOutOfTheMiddle) {
    test::startWithoutHud();
    for (const int32_t scale : {80, 115, 150}) {
        for (const int32_t style : {0, 1}) {
            for (const Anchor anchor : {Anchor::Left, Anchor::Right}) {
                config.theme.scale = scale;
                config.theme.style = style;
                config.theme.anchor = static_cast<int32_t>(anchor);
                const Panel panel(config.theme, 6);
                const ColorPickerPlaces places(config.theme, panel, lookOf(config.theme).colorPicker, true);
                CHECK(places.frame.x >= 192.0F && places.frame.right() <= 3648.0F);
                CHECK(places.frame.y >= 108.0F && places.frame.bottom() <= 2052.0F);
                CHECK(places.frame.right() <= 1780.0F || places.frame.x >= 2060.0F);
                CHECK(places.firstRecent.bottom() < places.frame.bottom());
                CHECK(places.hues.width > 2.0F * places.previousHue.width);
            }
        }
    }
}
