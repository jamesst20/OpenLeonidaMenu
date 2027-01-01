#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/controls.hpp"
#include "core/shared.hpp"
#include "core/store.hpp"

#include <optional>

using namespace ol;

namespace {

void load(std::string_view text) {
    loadSettings(text.data(), text.size());
}

std::optional<std::string> changes() {
    static char text[SharedBlock::settingsCapacity];
    if (!haveSettingsChanged()) {
        return std::nullopt;
    }
    TextWriter writer(text);
    return std::string(text, writeSettings(writer));
}

} // namespace

TEST(startsWithInitialValues) {
    test::startWithoutHud();
    test::flag = false;
    test::speed = 9;
    loadSettings(nullptr, 0);
    CHECK(test::flag);
    CHECK_EQUAL(test::speed, 3);
    CHECK_EQUAL(test::size, 1.0F);
    CHECK_EQUAL(test::color, 1);
    CHECK_EQUAL(config.theme.scale, 115);
}

TEST(readsWhatItWrote) {
    test::startWithoutHud();
    load("");
    CHECK(!changes());

    test::flag = false;
    test::size = 1.75F;
    test::color = 2;
    const std::string text = changes().value_or("");
    CHECK(text.find("flag=0\n") != std::string::npos);
    CHECK(!changes());

    load("");
    CHECK(test::flag);
    load(text);
    CHECK(!test::flag);
    CHECK_EQUAL(test::size, 1.75F);
    CHECK_EQUAL(test::color, 2);
}

TEST(ignoresWhatItDoesNotUnderstand) {
    test::startWithoutHud();
    load("# note\n\nunknown=5\nspeed\n speed = 7 \r\nflag=yes\ncolor=9\nsize=big\n");
    CHECK_EQUAL(test::speed, 7);
    CHECK(test::flag);
    CHECK_EQUAL(test::color, 1);
    CHECK_EQUAL(test::size, 1.0F);
}

TEST(keepsWhatAnotherVersionSaved) {
    test::startWithoutHud();
    load("# note\ngarage0=00000a\nspeed=7\n other = a = b \r\nnothing\nlast=1");
    CHECK(!changes());
    test::speed = 8;
    const std::string text = changes().value_or("");
    CHECK(text.find("speed=8\n") != std::string::npos);
    CHECK(text.find("speed=7") == std::string::npos);
    CHECK(text.ends_with("\ngarage0=00000a\nother = a = b\nlast=1\n"));
    CHECK(text.find("nothing") == std::string::npos);

    /* No more of them each time. */
    load(text);
    test::speed = 9;
    const std::string again = changes().value_or("");
    CHECK_EQUAL(again.size(), text.size());
    load("");
}

TEST(savesWholeLinesOnly) {
    test::startWithoutHud();
    const std::string line = "unknown=" + std::string(100, 'x') + "\n";
    load(line);
    char text[4096];
    TextWriter all(text);
    const size_t length = writeSettings(all);
    CHECK_EQUAL(std::string_view(text, length).substr(length - line.size()), line);
    TextWriter tooShort(text, length - 10);
    CHECK_EQUAL(writeSettings(tooShort), length - line.size());
    load("");
}

TEST(bringsValuesIntoRange) {
    test::startWithoutHud();
    load("max_options=999\naccent=-4\nmenu_scale=1\nanchor=77\nopen_left=6\nsize=9.5\nspeed=99999999999\n");
    CHECK_EQUAL(config.theme.rows, mostRows);
    CHECK_EQUAL(config.theme.accent, 0);
    CHECK_EQUAL(config.theme.scale, 80);
    CHECK_EQUAL(config.theme.anchor, static_cast<int32_t>(Anchor::Right));
    CHECK_EQUAL(openComboButtons(), buttons::l3 | buttons::r3);
    CHECK_EQUAL(test::size, 2.0F);
    CHECK_EQUAL(test::speed, 10);
}

TEST(theLastLineNeedsNoEnd) {
    test::startWithoutHud();
    load("speed=8");
    CHECK_EQUAL(test::speed, 8);
}

TEST(keepsNumbers) {
    test::startWithoutHud();
    load("numbers=00000a0000003_____\n");
    CHECK_EQUAL(test::numbers[0], 10U);
    CHECK_EQUAL(test::numbers[1], 0U);
    CHECK_EQUAL(test::numbers[2], 0xffffffffU);
    CHECK_EQUAL(test::numbers[3], 0U);

    test::numbers[2] = 0x12345678;
    const std::string text = changes().value_or("");
    CHECK(text.find("numbers=00000a0000000id5pU\n") != std::string::npos);
    load("");
    CHECK_EQUAL(test::numbers[0], 0U);
    load(text);
    CHECK_EQUAL(test::numbers[2], 0x12345678U);
}

TEST(stopsAtWhatIsNotANumber) {
    test::startWithoutHud();
    load("numbers=000001?00002000003\n");
    CHECK_EQUAL(test::numbers[0], 1U);
    CHECK_EQUAL(test::numbers[1], 0U);
    CHECK_EQUAL(test::numbers[2], 0U);

    load("numbers=00000100000");
    CHECK_EQUAL(test::numbers[0], 1U);
    CHECK_EQUAL(test::numbers[1], 0U);

    load("numbers=000001000002000003000004000005\n"); /* more than there is room for */
    CHECK_EQUAL(test::numbers[3], 4U);
}

TEST(keepsATypedText) {
    test::startWithoutHud();
    load("name= My=car \n");
    CHECK_EQUAL(test::name, "My=car");
    copyText(test::name, "Caf\u00e9");
    const std::string text = changes().value_or("");
    CHECK(text.find("name=Caf\u00e9\n") != std::string::npos);
    load("");
    CHECK_EQUAL(test::name, "");
    load(text);
    CHECK_EQUAL(test::name, "Caf\u00e9");

    /* No half letters, and one line. */
    load("name=123456\u00e9\n");
    CHECK_EQUAL(test::name, "123456");
    load("name=12345\u00e9\n");
    CHECK_EQUAL(test::name, "12345\u00e9");
    copyText(test::name, "a\nb\tc");
    CHECK_EQUAL(test::name, "a b c");
    copyText(test::name, "\u20ac\u20ac\u20ac");
    CHECK_EQUAL(test::name, "\u20ac\u20ac");
}

TEST(keepsColors) {
    test::startWithoutHud();
    uint32_t (&colors)[coloredPartCount] = config.theme.colors;
    load("color_title_text=#1aB2c3\ncolor_values=#12345\ncolor_icons=none\ncolor_options=#00000g\n");
    CHECK_EQUAL(colors[static_cast<int32_t>(ColoredPart::TitleText)], 0x1AB2C3U);
    CHECK_EQUAL(colors[static_cast<int32_t>(ColoredPart::ValueText)], noColor);
    CHECK_EQUAL(colors[static_cast<int32_t>(ColoredPart::Icons)], noColor);
    CHECK_EQUAL(colors[static_cast<int32_t>(ColoredPart::RowText)], noColor);

    colors[static_cast<int32_t>(ColoredPart::Background)] = 0x00000F;
    const std::string text = changes().value_or("");
    CHECK(text.find("color_title_text=#1AB2C3\n") != std::string::npos);
    CHECK(text.find("color_background=#00000F\n") != std::string::npos);
    CHECK(text.find("color_values=none\n") != std::string::npos);
    load("");
    CHECK_EQUAL(colors[static_cast<int32_t>(ColoredPart::Background)], noColor);
    load(text);
    CHECK_EQUAL(colors[static_cast<int32_t>(ColoredPart::Background)], 0x00000FU);
}

TEST(aPartHasItsOwnColorOrTheOneOfTheTheme) {
    test::startWithoutHud();
    config.theme.accent = 1;
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0x00FF00U);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionRight), 0x008000U);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::Background), 0x0A0A0AU);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::RowText), 0xFFFFFFU);

    config.theme.colors[static_cast<int32_t>(ColoredPart::SelectionLeft)] = 0;
    config.theme.backgroundOpacity = 80;
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0U);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::TitleBar), 0x00FF00U);

    resetLayout(); /* leaves the colors alone */
    CHECK_EQUAL(config.theme.accent, 1);
    CHECK_EQUAL(lookOf(config.theme).menu.background.opacity, 80);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0U);
    resetColorsAndFonts();
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), 0x00FF00U);
    CHECK_EQUAL(lookOf(config.theme).menu.background.opacity, 90);
}

/* The player may close the game without closing the menu first. */
TEST(savesWhatThePlayerChoosesWhileTheMenuIsOpen) {
    constexpr int32_t second = 60; /* frames */
    test::start();
    test::openMenu();
    CHECK(test::choose("Inner"));
    test::frames(second);
    const int32_t before = test::game.saves;
    CHECK(test::choose("Flag"));
    test::frames(second);
    CHECK(isMenuOpen());
    CHECK_EQUAL(test::game.saves, before + 1);
    CHECK(test::game.saved.find("flag=0") != std::string::npos);
    test::frames(second);
    CHECK_EQUAL(test::game.saves, before + 1);
}
