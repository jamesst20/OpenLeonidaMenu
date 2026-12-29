#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item allOffItems[] = {
    Action("Disable all mods", switchAllOff)
        .about("Switches off everything that changes the game; the settings of the menu stay"),
    Action("Undo: disable all mods", undoAllOff)
        .about("Switches on again what that switched off, until the game closes"),
    Submenu("Active mods", activeModsPage).about("All that is on now, from every page; switch it off here"),
};

constexpr Item lookSettingItems[] = {
    Choice("Theme", config.theme.accent, themeNames)
        .icon(icons::brush)
        .color([](const Item & /*item*/) { return colorOf(config.theme, ColoredPart::SelectionLeft); })
        .about("Your own ones go into the folder \"themes\" beside the settings on the console"),
    Submenu("Colours & Fonts", colorsPage).icon(icons::brush),
    Submenu("Layout", layoutPage).icon(icons::laptop),
};

constexpr Item shortcutItems[] = {
    Submenu("Hotkeys", hotkeysPage).about("Hold R3 and R1 and press another button, without opening the menu"),
    Submenu("Quick wheel", quickWheelPage)
        .about("Up to 40 rows of the menu at hand while you play; Triangle on a row adds it"),
};

constexpr Item buttonItems[] = {
    Choice("Open menu: left button", config.openLeft, openLeftNames),
    Choice("Open menu: right button", config.openRight, openRightNames),
    Toggle("Search with R3", config.search)
        .needs(needs<typingNeeds>)
        .about("Finds rows by their name, on this page and the pages below it"),
};

constexpr Item connectionItems[] = {
    Toggle("Allow external apps (HTTP API)", config.otherPrograms)
        .about("Every app and web page on your network can use this menu, through port 8114"),
    Toggle("Enable external input", config.externalInput)
        .about("A program can play like a controller, on port 8115; not part of the HTTP API"),
};

} // namespace

const Rows allOffRows = allOffItems;
const Rows lookSettingRows = lookSettingItems;
const Rows shortcutRows = shortcutItems;
const Rows buttonRows = buttonItems;
const Rows connectionRows = connectionItems;
