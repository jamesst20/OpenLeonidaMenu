#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "core/themes.hpp"
#include "ol/ol.hpp"

using namespace ol;

TEST(theThemesOfThePlayerAreInTheSettings) {
    const OwnTheme themes[] = {{.name = "Beach", .left = 0x112233}};
    test::start(nullptr, themes);
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::select("Theme"));
    CHECK(test::shows(">Coral Bay"));
    test::press(buttons::padLeft); /* from the first one to the last one */
    CHECK(test::shows(">Beach"));
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::ControlsLeft), 0U); /* what the theme says for this part */
    test::press(test::openCombo);
    CHECK(test::game.saved.find("accent=themes/Beach\n") != std::string::npos);

    test::openMenu();
    test::press(buttons::square);
    CHECK(test::shows(">Coral Bay"));
}
