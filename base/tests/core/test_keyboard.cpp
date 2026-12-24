#include "check.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"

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
