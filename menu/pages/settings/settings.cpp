#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Theme", config.theme.accent, accentNames).icon(icons::brush),
    Submenu("Layout", layoutPage).icon(icons::laptop),
    Submenu("Hotkeys", hotkeysPage),
    Action("Disable all mods", switchAllOff),
    Section("Open menu"),
    Choice("Open menu: left button", config.openLeft, openLeftNames),
    Choice("Open menu: right button", config.openRight, openRightNames),
};

} // namespace

const Page settingsPage = {.title = "Settings Menu", .items = items};
