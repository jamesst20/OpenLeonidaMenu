#include "check.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "ol/keyboard.hpp"

using namespace ol;
using fake::Keyboard;

namespace {

std::string typed;

void keep(const char *text) {
    typed = text;
}

} // namespace

TEST(typesAText) {
    test::start();
    Keyboard::use();
    typed.clear();
    CHECK(typeText("Name", "Caf\u00e9 \u20ac", keep));
    CHECK(isTyping());
    CHECK(!typeText("Name", "", keep));
    CHECK(Keyboard::title == u"Name");
    CHECK(Keyboard::start == u"Caf\u00e9 \u20ac");
    test::frames(3);
    CHECK_EQUAL(typed, "");
    Keyboard::confirm("Bar");
    CHECK_EQUAL(typed, "Bar");
    CHECK(!isTyping());
}

TEST(aCancelledTextIsNotUsed) {
    test::start();
    Keyboard::use();
    typed.clear();
    CHECK(typeText("Name", "", keep));
    Keyboard::cancel();
    CHECK(!isTyping());
    CHECK_EQUAL(typed, "");
}

TEST(theKeyboardStaysAwayFromOtherScreens) {
    test::start();
    CHECK(!typeText("Name", "", keep));
    Keyboard::use();
    Keyboard::showSystemScreen(true);
    CHECK(!typeText("Name", "", keep));
    Keyboard::showSystemScreen(false);
    CHECK(typeText("Name", "", keep));
}

TEST(aNumberOfTheMenuCanBeTyped) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Speed"));
    test::press(buttons::cross); /* no keyboard in this version of the game */
    CHECK_EQUAL(test::speed, 3);
    CHECK(!test::shows(">Type<"));

    Keyboard::use();
    test::frame();
    CHECK(test::shows(">Type<"));
    test::press(buttons::cross);
    CHECK_EQUAL(Keyboard::opened, 1);
    CHECK(Keyboard::title == u"Speed");
    CHECK(Keyboard::start == u"3");
    Keyboard::confirm("8");
    CHECK_EQUAL(test::speed, 8);
    CHECK(test::shows(">8x<"));

    test::press(buttons::cross);
    Keyboard::confirm("fast");
    CHECK_EQUAL(test::speed, 8);
    CHECK(test::shows("not a number"));

    test::press(buttons::cross);
    Keyboard::cancel();
    CHECK_EQUAL(test::speed, 8);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("speed=8\n") != std::string::npos);
}
