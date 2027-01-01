#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Item allOffItems[] = {
    Action("Disable all mods", switchAllOff)
        .foundBy("reset turn off everything")
        .about("Switches off everything that changes the game; the settings of the menu stay"),
    Action("Undo: disable all mods", undoAllOff)
        .about("Switches on again what that switched off, until the game closes"),
};

constexpr Item lookSettingItems[] = {
    Choice("Theme", config.theme.accent, Names::asTheyAre(themeNames))
        .icon(icons::brush)
        .color([](const Item & /*item*/) { return colorOf(config.theme, ColoredPart::Message); })
        .about("Your own ones go into the folder \"themes\" beside the settings on the console"),
    Submenu("Colours & fonts", colorsPage)
        .icon(icons::brush)
        .about("Your own colours for the menu, and how its texts look"),
    Submenu("Layout", layoutPage).icon(icons::laptop).about("Where the menu is, how big it is, and what it shows"),
    Submenu("Language", languagePage)
        .icon(icons::people)
        .about("Your own ones go into the folder \"languages\" beside the settings on the console"),
};

constexpr Item shortcutItems[] = {
    Submenu("Hotkeys", hotkeysPage)
        .about("Hold some buttons and press another one to use a row, without opening the menu"),
    Submenu("Quick wheel", quickWheelPage)
        .about("Up to 40 rows of the menu at hand while you play; Triangle on a row adds it"),
};

constexpr Item buttonItems[] = {
    Choice("Open menu: left button", config.openLeft, openLeftNames)
        .about("Press it together with the right button to open the menu"),
    Choice("Open menu: right button", config.openRight, openRightNames)
        .about("Press it together with the left button to open the menu"),
    Toggle("Search with R3", config.search)
        .needs(needs<typingNeeds>)
        .about("Finds rows by their name, on this page and the pages below it"),
};

constexpr Item connectionItems[] = {
    Toggle("Allow external apps", config.otherPrograms)
        .foundBy("http api network")
        .about("Every app and web page on your network can use this menu: the HTTP API on port 8114"),
    Toggle("Allow external input", config.externalInput)
        .foundBy("enable controller")
        .about("A program can play like a controller, on port 8115; not part of the HTTP API"),
    Toggle("Ask GitHub for new versions", config.updateCheck)
        .foundBy("update internet network look")
        .about("Once each time the menu is loaded; a dot leads you to a newer one, nothing is downloaded"),
};

} // namespace

const Rows allOffRows = allOffItems;
const Rows lookSettingRows = lookSettingItems;
const Rows shortcutRows = shortcutItems;
const Rows buttonRows = buttonItems;
const Rows connectionRows = connectionItems;
