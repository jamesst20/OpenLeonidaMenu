#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "core/themes.hpp"
#include "ol/ol.hpp"

#include <cmath>

using namespace ol;

namespace {

/* As the guidelines for web pages have it: from 1 for the same brightness to 21 for black on white. */
double contrast(uint32_t a, uint32_t b) {
    const auto brightness = [](uint32_t color) {
        const auto part = [&](uint32_t shift) {
            const double value = ((color >> shift) & 0xFF) / 255.0;
            return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        return (0.2126 * part(16)) + (0.7152 * part(8)) + (0.0722 * part(0));
    };
    const double first = brightness(a) + 0.05;
    const double second = brightness(b) + 0.05;
    return std::max(first, second) / std::min(first, second);
}

} // namespace

TEST(theThemesOfThePlayerAreInTheSettings) {
    OwnTheme themes[] = {test::ownTheme("Beach")};
    themes[0].look.row.switchOn.background.from = 0x112233;
    test::start(nullptr, themes);
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::select("Theme"));
    CHECK(test::shows(">Dusk Compact"));
    test::press(buttons::padLeft); /* from the first one to the last one */
    CHECK(test::shows(">Beach"));
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::Controls), 0x112233U);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("theme=themes/Beach\n") != std::string::npos);

    test::openMenu();
    test::press(buttons::square);
    CHECK(test::shows(">Dusk Compact"));
}

TEST(everyThemeCanBeRead) {
    test::start();
    for (int32_t i = 0; i < builtInThemes.size(); i++) {
        config.theme.accent = i;
        const auto isReadable = [](ColoredPart text, ColoredPart behind) {
            return isBright(colorOf(config.theme, text)) != isBright(colorOf(config.theme, behind));
        };
        CHECK(isReadable(ColoredPart::TitleText, ColoredPart::TitleBar));
        CHECK(isReadable(ColoredPart::RowText, ColoredPart::Background));
        CHECK(isReadable(ColoredPart::ValueText, ColoredPart::Background));
        CHECK(isReadable(ColoredPart::SelectedText, ColoredPart::SelectionLeft));
        CHECK(isReadable(ColoredPart::SelectedText, ColoredPart::SelectionRight));
        CHECK(isReadable(ColoredPart::SelectedValues, ColoredPart::SelectionRight));
        CHECK(isReadable(ColoredPart::ButtonText, ColoredPart::ButtonBar));
        CHECK(isReadable(ColoredPart::ExplanationText, ColoredPart::ExplanationBar));
        const Look &look = builtInThemes[i].look;
        CHECK(isBright(look.message.text) != isBright(look.message.background.from));
        CHECK(isBright(look.problem.text) != isBright(look.problem.background.from));
    }
}

TEST(iconsStayClearOnTheSelectedRow) {
    for (const BuiltInTheme &theme : builtInThemes) {
        const Look &look = theme.look;
        CHECK(contrast(look.selectedRow.icon, look.selection.background.from) > 4.5);
        CHECK(contrast(look.wheel.selectedSlice.icon, look.wheel.selectedSlice.background.from) > 4.5);
    }
}
