#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "settings/settings.hpp"
#include "vehicle/stunts.hpp"

#include "core/shared.hpp"
#include "core/shortcuts.hpp"
#include "ol/ol.hpp"

#include <sstream>
#include <string>
#include <vector>

using namespace ol;

namespace {

void openLayout() {
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Layout"));
}

} // namespace

TEST(layoutChangesApplyAndSave) {
    test::start();
    openLayout();
    CHECK(rows::select("Menu size"));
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
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Search with R3"));
    CHECK(rows::choose("Layout"));
    CHECK(rows::select("Explain the rows"));
    CHECK(test::shows("Shows texts like this one"));
    test::press(buttons::cross);
    CHECK(!test::shows("Shows texts like this one"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("search_r3=0\n") != std::string::npos);
    CHECK(test::game.saved.find("show_explanations=0\n") != std::string::npos);
}

TEST(movementCanBeTurnedOff) {
    test::start();
    openLayout();
    CHECK(rows::choose("Smooth movement"));
    CHECK(!config.theme.movesSmoothly);
    test::press(test::openCombo);
    CHECK(!test::shows(">Layout<")); /* without fading */
    CHECK(test::game.saved.find("smooth_movement=0\n") != std::string::npos);
}

TEST(resetLayoutRestoresIt) {
    test::start("menu_scale=140\nanchor=2\n");
    openLayout();
    CHECK(rows::choose("Reset layout"));
    CHECK_EQUAL(config.theme.scale, 115);
    CHECK_EQUAL(config.theme.anchor, static_cast<int32_t>(Anchor::Right));
}

TEST(colorsOfAPartCanBePicked) {
    constexpr auto left = static_cast<int32_t>(ColoredPart::SelectionLeft);
    test::start("theme=Everglades\n");
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Colours & fonts"));
    CHECK(rows::choose("Own colours"));
    CHECK(rows::select("Selected row, left"));
    CHECK(test::shows(">Theme<"));
    const uint32_t ofTheme = test::selectedSample();
    test::press(buttons::cross);
    test::press(buttons::padDown); /* from the colour of the theme */
    CHECK(config.theme.colors[left] != noColor);
    CHECK_EQUAL(colorOf(config.theme, ColoredPart::SelectionLeft), config.theme.colors[left]);
    test::press(buttons::circle);
    CHECK_EQUAL(config.theme.colors[left], noColor);
    CHECK_EQUAL(test::selectedSample(), ofTheme);

    test::press(buttons::cross);
    test::press(buttons::padDown);
    test::press(buttons::cross);
    CHECK(config.theme.colors[left] != noColor);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("color_selection_left=#") != std::string::npos);

    test::openMenu();
    CHECK(rows::select("Selected row, left"));
    test::press(buttons::square);
    CHECK_EQUAL(config.theme.colors[left], noColor);
}

TEST(disablingAllModsKeepsTheLooks) {
    test::start("show_header=0\nhotkey_up=1\n");
    config.theme.hints = static_cast<int32_t>(HintPlace::ScreenBottom);
    switchAllOff();
    CHECK(config.search);
    CHECK(!config.theme.showsHeader);
    CHECK_EQUAL(config.theme.hints, static_cast<int32_t>(HintPlace::ScreenBottom));
}

TEST(disablesAllModsButKeepsPreferences) {
    test::start("god_mode=1\nsuper_run=1\nflying_speed=300\nvehicle_gravity=2\nspeedometer=1\nspawn_inside=1\nspawn_"
                "random_style=1\n");
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Disable all mods"));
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
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Disable all mods"));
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
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Undo: disable all mods"));
    CHECK_EQUAL(test::game.message, "Your mods are on again.");
    CHECK(rows::choose("Undo: disable all mods"));
    CHECK_EQUAL(test::game.message, "There is nothing to undo.");
    test::press(test::openCombo);
    test::openMenu();
    CHECK(rows::select("Theme"));
    test::press(buttons::padRight);
    test::press(test::openCombo);
    const std::string &saved = test::game.saved;
    CHECK(saved.find("god_mode=1\n") != std::string::npos);
    CHECK(saved.find("vehicle_gravity=2\n") != std::string::npos);
    CHECK(saved.find("spawn_random_style=1\n") != std::string::npos);
}

/* The rows under a heading of quick access. */
std::vector<std::string> quickAccessRowsUnder(std::string_view heading) {
    std::vector<std::string> labels;
    bool isUnder = false;
    for (const Item &row : quickAccessPage.items) {
        if (row.kind() == ItemKind::Section) {
            isUnder = heading == row.label();
        } else if (isUnder) {
            labels.emplace_back(row.label());
        }
    }
    return labels;
}

TEST(quickAccessShowsWhatIsOnNow) {
    using Labels = std::vector<std::string>;
    test::start("spawn_inside=1\nexternal_input=1\n"); /* the first is on by itself, the other is no mod */
    test::openMenu();
    CHECK(rows::choose("Quick access"));
    CHECK(!test::shows(">On now<"));
    test::press(test::openCombo);

    test::start("god_mode=1\nvehicle_gravity=2\n");
    test::putRest(needs<Entity::invincibleNeeds>);
    test::openMenu();
    CHECK(rows::choose("Quick access"));
    CHECK(test::shows(">On now<"));
    CHECK_EQUAL(quickAccessRowsUnder("On now") == Labels({"God mode", "Vehicle gravity"}), true);
    CHECK(rows::select("Vehicle gravity"));
    CHECK(rows::choose("God mode"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("god_mode=0\n") != std::string::npos);
    CHECK(test::game.saved.find("used_last=player/god_mode\n") != std::string::npos);
}

TEST(quickAccessShowsNumbersThatAreNotNormal) {
    using Labels = std::vector<std::string>;
    test::start("handling_grip=200\nhandling_brakes=100\ntraffic_density=40\neffect_strength=50\n");
    test::frame();
    quickAccessPage.opened(quickAccessPage);
    CHECK_EQUAL(quickAccessRowsUnder("On now") == Labels({"Grip", "Amount of traffic"}), true);
    switchAllOff();
    quickAccessPage.opened(quickAccessPage);
    CHECK(quickAccessRowsUnder("On now").empty());
    undoAllOff();
    quickAccessPage.opened(quickAccessPage);
    CHECK_EQUAL(quickAccessRowsUnder("On now") == Labels({"Grip", "Amount of traffic"}), true);
}

TEST(theSettingsHaveNoListOfTheirOwnOfWhatIsOn) {
    test::start("god_mode=1\n");
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(!rows::select("Active mods"));
}

TEST(tellsWhenMoreModsAreOnThanFit) {
    test::start();
    test::frame();
    std::vector<bool *> toggles;
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            if (setting.toggle() && !*setting.toggle()) {
                toggles.push_back(setting.toggle());
                *setting.toggle() = true;
            }
        }
    }
    quickAccessPage.opened(quickAccessPage);
    const std::vector<std::string> labels = quickAccessRowsUnder("On now");
    for (bool *toggle : toggles) {
        *toggle = false;
    }
    CHECK(labels.size() > 2);
    CHECK_EQUAL(labels.back(), "There are more: switch some off first");
}

TEST(everyRowThatIsOnCanBeFoundAgain) {
    test::start("god_mode=1\nvehicle_gravity=2\nspawn_random_style=1\n");
    test::frame();
    quickAccessPage.opened(quickAccessPage);
    for (const Item &row : quickAccessPage.items) {
        if (row.kind() != ItemKind::Section) {
            CHECK(quickAccessPathOf(row));
        }
    }
}

TEST(undoesWhatTheUserDidNotChangeSince) {
    test::start("vehicle_gravity=2\nspawn_random_style=1\n");
    test::putRest(needs<Entity::velocityNeeds>);
    switchAllOff();
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Boost, jump & fly"));
    CHECK(rows::select("Vehicle gravity"));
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
    CHECK(rows::choose("Animations"));
    CHECK(rows::select("Smooth start"));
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

TEST(disablingAllModsMakesThePictureAndTheWaterNormal) {
    test::start("effect_grain=20\neffect_shadows=70\nwater_level=-5\n");
    test::putRest(
        needs<menu::natives::pictureEffectOn, menu::natives::pictureEffectStart, menu::natives::pictureEffectStop,
              menu::natives::pictureEffectSide, menu::natives::pictureEffectStrength, menu::natives::waterHeight>);
    switchAllOff();
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("Picture"));
    CHECK(rows::select("Grain"));
    CHECK(test::shows(">Off"));
    CHECK(rows::select("Shadows"));
    CHECK(test::shows(">Normal"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("effect_shadows=50\n") != std::string::npos);
    CHECK(test::game.saved.find("water_level=0\n") != std::string::npos);
    undoAllOff();
    test::press(test::openCombo);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("effect_grain=20\n") != std::string::npos);
    CHECK(test::game.saved.find("effect_shadows=70\n") != std::string::npos);
    CHECK(test::game.saved.find("water_level=-5\n") != std::string::npos);
}

TEST(theFirstRowsOfQuickAccessAreInTheMenu) {
    test::start();
    test::frame();
    CHECK_EQUAL(quickAccessPaths().size(), 3);
    for (int32_t i = 0; i < quickAccessPaths().size(); i++) {
        CHECK(openRow(quickAccessPaths().at(i)));
    }
    test::openMenu();
    CHECK(rows::choose("Quick access"));
    test::frame();
    CHECK(test::shows(">God mode<"));
}

TEST(hotkeysUseARowWhileR3AndR1AreHeld) {
    using Invincible = test::Recorded<natives::entityInvincible>;
    constexpr uint32_t hold = buttons::r3 | buttons::r1;
    test::start("hotkey_r1_right=player/god_mode\n");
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
    CHECK(rows::choose("Settings"));
    CHECK(rows::select("Theme"));
    test::press(buttons::padRight);
    test::game.host.shared->leave.isAsked = 1;
    test::frames(120);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK(test::game.saved.find("god_mode=1\n") != std::string::npos);
    CHECK(test::game.saved.find("vehicle_gravity=2\n") != std::string::npos);
}

/* When there is no room for all settings, the last ones are lost, such as the saved vehicles. */
TEST(fullSettingsHaveRoomForAWholeGarage) {
    constexpr size_t digits = 6;
    constexpr size_t mostNumbers = 320;
    constexpr size_t partsOfAVehicle = 150;
    constexpr size_t rowPaths = 18 * 1024; /* on the wheel and the like, which stay empty here */
    std::string number;
    while (number.size() < mostNumbers * digits) {
        number += "3vvvvv";
    }
    test::start();
    test::openMenu();
    test::press(test::openCombo);
    std::string full;
    std::istringstream lines(test::game.saved);
    for (std::string line; std::getline(lines, line);) {
        if (const size_t sign = line.find('='); sign != std::string::npos) {
            const std::string key = line.substr(0, sign);
            const bool isVehicle = key.starts_with("garage") && !key.starts_with("garage_");
            full += key + "=" + number.substr(0, isVehicle ? partsOfAVehicle * digits : number.size()) + "\n";
        }
    }
    test::start(full.c_str());
    test::openMenu();
    test::press(test::openCombo);
    CHECK(test::game.saved.find("garage_name99=3vvvvv") != std::string::npos);
    CHECK(test::game.saved.size() + rowPaths < SharedBlock::settingsCapacity);
}
