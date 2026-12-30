#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "core/themes.hpp"
#include "ol/ol.hpp"

using namespace ol;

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
