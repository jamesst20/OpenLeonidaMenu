#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Theme", config.theme.accent, themeNames)
        .icon(icons::brush)
        .color([](const Item & /*item*/) { return colorOf(config.theme, ColoredPart::SelectionLeft); })
        .about("Your own ones go into the folder \"themes\" beside the settings on the console"),
    Submenu("Colours & Fonts", colorsPage).icon(icons::brush),
    Submenu("Layout", layoutPage).icon(icons::laptop),
    Submenu("Hotkeys", hotkeysPage).about("Hold R3 and R1 and press another button, without opening the menu"),
    Submenu("Quick wheel", quickWheelPage)
        .about("Up to eight rows of the menu at hand while you play; Triangle on a row adds it"),
    Toggle("Search with R3", config.search)
        .needs(needs<typingNeeds>)
        .about("Finds rows by their name, on this page and the pages below it"),
    Action("Disable all mods", switchAllOff)
        .about("Switches off everything that changes the game; the settings of the menu stay"),
    Action("Undo: disable all mods", undoAllOff)
        .about("Switches on again what that switched off, until the game closes"),
    Submenu("Active mods", activeModsPage).about("All that is on now, from every page; switch it off here"),
    Section("Open menu"),
    Choice("Open menu: left button", config.openLeft, openLeftNames),
    Choice("Open menu: right button", config.openRight, openRightNames),
    Section("External apps"),
    Toggle("Allow external apps (HTTP API)", config.otherPrograms)
        .about("Every app and web page on your network can use this menu, through port 8114"),
    Section("External controller"),
    Toggle("Enable external input", config.externalInput)
        .about("A program can play like a controller, on port 8115; not part of the HTTP API"),
};

} // namespace

const Page settingsPage = {.title = "Settings Menu", .items = items};
