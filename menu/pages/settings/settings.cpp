#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Choice("Theme", config.theme.accent, accentNames).icon(icons::brush),
    Submenu("Layout", layoutPage).icon(icons::laptop),
    Toggle("Search with R3", config.search)
        .needs(needs<typingNeeds>)
        .about("Finds rows by their name, on this page and the pages below it"),
    Section("Open menu"),
    Choice("Open menu: left button", config.openLeft, openLeftNames),
    Choice("Open menu: right button", config.openRight, openRightNames),
    Section("External apps"),
    Toggle("Allow external apps", config.otherPrograms)
        .about("Every app and web page on your network can use this menu, through port 8114"),
};

} // namespace

const Page settingsPage = {.title = "Settings Menu", .items = items};
