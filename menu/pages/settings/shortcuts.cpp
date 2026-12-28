#include "settings/settings.hpp"

using namespace ol;

namespace {

/* What a hotkey could do until it could be any row of the menu, in the order of `oldNames`. */
constexpr const char *oldRows[] = {
    "self_menu/god_mode",
    "self_menu/full_heal",
    "self_menu/movement/no_clip",
    "self_menu/movement/super_run",
    "self_menu/stealth_invisibility/invisible",
    "misc_menu/view_camera/player_camera/first_person_on_foot",
    "misc_menu/view_camera/camera/free_cam",
    "teleport_menu/teleport_to_waypoint",
    "teleport_menu/teleport_to_objective",
    "vehicle_menu/repair_vehicle",
    "vehicle_menu/flip_upright",
    "vehicle_menu/driving/boost_now",
    "wanted_level_menu/never_wanted",
    "wanted_level_menu/clear_wanted_level",
    "weapon_menu/infinite_ammo",
    "settings_menu/disable_all_mods",
};

constexpr const char *oldNames[] = {
    "None",         "God mode",     "Full heal",   "No clip",       "Super run",      "Invisible",
    "First person", "Free cam",     "To waypoint", "To objective",  "Repair vehicle", "Flip upright",
    "Boost",        "Never wanted", "Clear stars", "Infinite ammo", "All mods off",   nullptr,
};
static_assert(count(oldNames) == count(oldRows) + 2, "one name for each row");

constexpr uint32_t oldButtons[] = {
    buttons::padUp, buttons::padDown, buttons::padLeft, buttons::padRight,
    buttons::cross, buttons::circle,  buttons::square,  buttons::triangle,
};

int32_t oldChoices[count(oldButtons)];

constexpr Setting settings[] = {
    {"hotkey_up", oldChoices[0], oldNames, 0},     {"hotkey_down", oldChoices[1], oldNames, 0},
    {"hotkey_left", oldChoices[2], oldNames, 0},   {"hotkey_right", oldChoices[3], oldNames, 0},
    {"hotkey_cross", oldChoices[4], oldNames, 0},  {"hotkey_circle", oldChoices[5], oldNames, 0},
    {"hotkey_square", oldChoices[6], oldNames, 0}, {"hotkey_triangle", oldChoices[7], oldNames, 0},
};

constexpr const char *firstQuickAccess[] = {
    "self_menu/god_mode",
    "self_menu/full_heal",
    "teleport_menu/teleport_to_waypoint",
};

void init() {
    for (int32_t i = 0; i < count(oldButtons); i++) {
        if (oldChoices[i] != 0) {
            offerHotkey(oldButtons[i], oldRows[oldChoices[i] - 1]);
            oldChoices[i] = 0;
        }
    }
    startQuickAccessWith(firstQuickAccess);
}

} // namespace

const Feature firstShortcutsFeature = {.settings = settings, .init = init};
