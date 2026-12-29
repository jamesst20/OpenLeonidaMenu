#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "settings/settings.hpp"
#include "vehicle/stunts.hpp"

#include "core/shortcuts.hpp"
#include "ol/ol.hpp"

#include <string>
#include <vector>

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

TEST(disablingAllModsLeavesTheRestToTheGame) {
    test::start(
        "wet_ground=1\nsnowfall=2\nwind=3\nclouds=1\nwaves=5\nwater_color=6\ntyre_smoke=1\ncondition_lucia=1\n");
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Disable all mods"));
    test::press(test::openCombo);
    const std::string &saved = test::game.saved;
    for (const char *line : {"wet_ground=0\n", "snowfall=0\n", "wind=0\n", "clouds=0\n", "waves=0\n", "water_color=0\n",
                             "tyre_smoke=0\n", "condition_lucia=0\n"}) {
        CHECK(saved.find(line) != std::string::npos);
    }
}

TEST(disablingAllModsCanBeUndone) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    test::start("god_mode=1\nvehicle_gravity=2\nspawn_random_style=1\nspawn_inside=1\n");
    Invincible::use();
    test::putRest(needs<Entity::invincibleNeeds>);
    switchAllOff();
    switchAllOff(); /* when nothing is on, this changes nothing */
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Undo: disable all mods"));
    CHECK_EQUAL(test::game.message, "Your mods are on again.");
    CHECK(test::choose("Undo: disable all mods"));
    CHECK_EQUAL(test::game.message, "There is nothing to undo.");
    test::press(test::openCombo);
    test::openMenu();
    CHECK(test::select("Theme"));
    test::press(buttons::padRight);
    test::press(test::openCombo);
    const std::string &saved = test::game.saved;
    CHECK(saved.find("god_mode=1\n") != std::string::npos);
    CHECK(saved.find("vehicle_gravity=2\n") != std::string::npos);
    CHECK(saved.find("spawn_random_style=1\n") != std::string::npos);
}

TEST(showsTheActiveMods) {
    test::start("spawn_inside=1\n");
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Active mods"));
    CHECK(test::shows(">No mod is on<"));
    test::press(test::openCombo);

    test::start("god_mode=1\nvehicle_gravity=2\n");
    test::putRest(needs<Entity::invincibleNeeds>);
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Active mods"));
    CHECK(test::shows(">Self Menu<"));
    CHECK(test::shows(">God mode<"));
    CHECK(test::shows(">Driving<"));
    CHECK(!test::shows(">Spawn inside<"));
    int32_t godModes = 0;
    for (const Item &row : activeModsPage.items) {
        godModes += std::string_view(row.label()) == "God mode" ? 1 : 0;
    }
    CHECK_EQUAL(godModes, 1);
    CHECK(test::choose("God mode"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("god_mode=0\n") != std::string::npos);
}

TEST(tellsWhenMoreModsAreOnThanFit) {
    test::start();
    std::vector<bool *> toggles;
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            if (setting.toggle() && !*setting.toggle()) {
                toggles.push_back(setting.toggle());
                *setting.toggle() = true;
            }
        }
    }
    activeModsPage.opened(activeModsPage);
    const List<const Item> rows = activeModsPage.items;
    const std::string last = rows[rows.size() - 1].label();
    const bool isRowBefore = rows[rows.size() - 2].kind() != ItemKind::Section;
    for (bool *toggle : toggles) {
        *toggle = false;
    }
    CHECK_EQUAL(last, "There are more: switch some off first");
    CHECK(isRowBefore);
}

TEST(undoesWhatTheUserDidNotChangeSince) {
    test::start("vehicle_gravity=2\nspawn_random_style=1\n");
    test::putRest(needs<Entity::velocityNeeds>);
    switchAllOff();
    test::openMenu();
    CHECK(test::choose("Vehicle Menu"));
    CHECK(test::choose("Driving"));
    CHECK(test::select("Car gravity"));
    test::press(buttons::padRight); /* now it is 1 */
    undoAllOff();
    test::press(test::openCombo);
    CHECK(test::game.saved.find("vehicle_gravity=1\n") != std::string::npos);
    CHECK(test::game.saved.find("spawn_random_style=1\n") != std::string::npos);
}

TEST(disablingAllModsKeepsWhatIsNotOffAtFirst) {
    test::start("animation_blend=1\n"); /* Smooth, which it always is at first */
    switchAllOff();
    test::frames(2);
    test::openMenu();
    CHECK(test::choose("Animations Menu"));
    CHECK(test::select("Blend"));
    CHECK(test::shows(">Smooth"));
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

TEST(everyOldHotkeyHasItsRow) {
    for (int32_t choice = 1; choice <= 16; choice++) {
        test::start(("hotkey_up=" + std::to_string(choice) + "\n").c_str());
        test::frame();
        CHECK(hotkeyPath(0));
        if (!openRow(hotkeyPath(0))) {
            CHECK_EQUAL(hotkeyPath(0).text, "a row of the menu");
        }
    }
}

TEST(theFirstRowsOfQuickAccessAreInTheMenu) {
    test::start();
    test::frame();
    CHECK_EQUAL(quickAccessPaths().size(), 3);
    for (int32_t i = 0; i < quickAccessPaths().size(); i++) {
        CHECK(openRow(quickAccessPaths().at(i)));
    }
    test::openMenu();
    CHECK(test::choose("Quick access"));
    test::frame();
    CHECK(test::shows(">God mode<"));
}

TEST(hotkeysUseARowWhileR3AndR1AreHeld) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    constexpr uint32_t hold = buttons::r3 | buttons::r1;
    test::start("hotkey_up=1\nhotkey_right=1\n");
    Invincible::use();
    test::putRest(needs<Entity::invincibleNeeds>);
    test::press(buttons::r3 | buttons::padRight);
    CHECK(isMenuOpen()); /* what opens the menu is not a hotkey */
    test::press(test::openCombo);
    test::game.message.clear();
    CHECK_EQUAL(test::frame(hold | buttons::padRight | buttons::cross), buttons::padRight); /* only the hotkey */
    test::frame();
    CHECK_EQUAL(test::game.message, "God mode: On");
    test::press(hold | buttons::padRight);
    CHECK_EQUAL(test::game.message, "God mode: Off");
    test::game.message.clear();
    test::press(test::openCombo); /* this one opens the menu */
    CHECK(isMenuOpen());
    CHECK(test::game.message.empty());
}

TEST(theModsAreOffButStayOnForTheNextBuild) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    test::start("god_mode=1\nvehicle_gravity=2\n");
    Invincible::use();
    test::putRest(needs<Entity::invincibleNeeds>);
    test::frames(3);
    CHECK_EQUAL(Invincible::args[2].u, 1);
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::select("Theme"));
    test::press(buttons::padRight);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(120);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK(test::game.saved.find("god_mode=1\n") != std::string::npos);
    CHECK(test::game.saved.find("vehicle_gravity=2\n") != std::string::npos);
}
