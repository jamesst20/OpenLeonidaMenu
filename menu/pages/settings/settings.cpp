#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Theme", config.theme.accent, themeNames).icon(icons::brush),
    Submenu("Colours & Fonts", colorsPage).icon(icons::brush),
    Submenu("Layout", layoutPage).icon(icons::laptop),
    Submenu("Hotkeys", hotkeysPage),
    Toggle("Search a page with R3", config.search).needs(needs<typingNeeds>),
    Action("Disable all mods", switchAllOff),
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
