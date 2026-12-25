#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "settings/settings.hpp"
#include "vehicle/stunts.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

void openLayout() {
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Layout"));
}

} // namespace

TEST(layoutChangesApplyAndSave) {
    test::start();
    openLayout();
    CHECK(test::select("Menu scale"));
    test::press(buttons::padRight);
    CHECK_EQUAL(config.theme.scale, 120);
    CHECK(test::shows(">120%<"));
    CHECK(test::shows(">Position<"));
    CHECK(test::shows(">2/20<"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("menu_scale=120\n") != std::string::npos);
}

TEST(searchAndExplanationsCanBeTurnedOff) {
    test::start();
    test::putRest(typingNeeds.ids);
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Search with R3"));
    CHECK(test::choose("Layout"));
    CHECK(test::select("Explain the rows"));
    CHECK(test::shows("Shows texts like this one"));
    test::press(buttons::cross);
    CHECK(!test::shows("Shows texts like this one"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("search_r3=0\n") != std::string::npos);
    CHECK(test::game.saved.find("show_explanations=0\n") != std::string::npos);
}

TEST(resetLayoutRestoresIt) {
    test::start("menu_scale=140\nanchor=2\n");
    openLayout();
    CHECK(test::choose("Reset layout"));
    CHECK_EQUAL(config.theme.scale, 115);
    CHECK_EQUAL(config.theme.anchor, static_cast<int32_t>(Anchor::Right));
}

TEST(colorsOfAPartCanBeChanged) {
    test::start("accent=2\n");
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Colours & Fonts"));
    CHECK(test::choose("Own colours"));
    CHECK(test::shows(">of the theme<"));
    CHECK(test::select("Part"));
    test::press(buttons::padRight);
    test::press(buttons::padRight); /* the left end of the selected row */
    CHECK(test::select("Red"));
    test::press(buttons::padRight); /* from the color of the theme */
    CHECK_EQUAL(config.theme.colors[static_cast<int32_t>(ColoredPart::SelectionLeft)], 0xED283CU);
    CHECK(test::shows(">#ED283C<"));

    /* Another part starts with its own color. */
    CHECK(test::select("Part"));
    test::press(buttons::padRight);
    CHECK(test::shows(">of the theme<"));
    test::press(buttons::padLeft);
    CHECK(test::shows(">#ED283C<"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("color_selection_left=#ED283C\n") != std::string::npos);

    test::openMenu();
    CHECK(test::choose("Use the colour of the theme"));
    CHECK_EQUAL(config.theme.colors[static_cast<int32_t>(ColoredPart::SelectionLeft)], noColor);
}

TEST(disablingAllModsKeepsTheLooks) {
    test::start("show_footer=0\nhotkey_up=1\n");
    config.theme.hints = static_cast<int32_t>(HintPlace::ScreenBottom);
    switchAllOff();
    CHECK(config.search);
    CHECK(config.theme.showsHeader);
    CHECK(!config.theme.showsFooter);
    CHECK_EQUAL(config.theme.hints, static_cast<int32_t>(HintPlace::ScreenBottom));
}

TEST(disablesAllModsButKeepsPreferences) {
    test::start("god_mode=1\nsuper_run=1\nflying_speed=300\nvehicle_gravity=2\nspeedometer=1\nspawn_inside=1\nspawn_"
                "random_style=1\n");
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Disable all mods"));
    test::press(test::openCombo);
    const std::string &saved = test::game.saved;
    CHECK(saved.find("god_mode=0\n") != std::string::npos);
    CHECK(saved.find("super_run=0\n") != std::string::npos);
    CHECK(saved.find("speedometer=0\n") != std::string::npos);
    CHECK(saved.find("vehicle_gravity=0\n") != std::string::npos);
    CHECK(saved.find("flying_speed=300\n") != std::string::npos);
    CHECK(saved.find("spawn_inside=1\n") != std::string::npos);
    CHECK(saved.find("spawn_random_style=0\n") != std::string::npos);
}

TEST(disablingAllModsEndsTheSpeedLimit) {
    test::start("throttle_boost=300\n");
    stunts::speedLimit = 50;
    switchAllOff();
    CHECK_EQUAL(stunts::speedLimit, 0);
    test::openMenu();
    test::press(test::openCombo);
    CHECK(test::game.saved.find("throttle_boost=0\n") != std::string::npos);
}

TEST(everyHotkeyHasItsRow) {
    test::start();
    const auto &[index, names, icons] = hotkeysPage.items[1].choice();
    for (*index = 1; *index < names.size(); ++*index) {
        test::game.help.clear();
        test::press(buttons::r3 | buttons::padUp);
        CHECK(test::game.help.find("no longer") == std::string::npos);
    }
    *index = 0;
}

TEST(hotkeysUseARowWhileR3IsHeld) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    test::start("hotkey_up=1\nhotkey_right=1\n");
    Invincible::use();
    test::putRest(needs<Entity::invincibleNeeds>);
    test::press(buttons::padUp);
    CHECK(test::game.help.find("God mode") == std::string::npos);
    const uint32_t hidden = test::frame(buttons::r3 | buttons::padUp | buttons::cross);
    CHECK_EQUAL(hidden, buttons::padUp | buttons::padRight); /* only what is a hotkey */
    test::frame();
    test::press(buttons::r3 | buttons::padUp);
    test::press(buttons::r3 | buttons::padUp);
    CHECK_EQUAL(test::game.help, "God mode: on");
    test::press(buttons::r3 | buttons::padUp);
    CHECK_EQUAL(test::game.help, "God mode: off");
    test::game.help.clear();
    test::press(test::openCombo); /* this one opens the menu */
    CHECK(isMenuOpen());
    CHECK(test::game.help.empty());
}
