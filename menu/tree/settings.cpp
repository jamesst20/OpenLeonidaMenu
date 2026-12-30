#include "tree/tree.hpp"

#include "about/about.hpp"
#include "misc/misc.hpp"
#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr Part buttonsParts[] = {
    buttonRows,
};
Page buttonsPage = {.title = "Buttons"};

constexpr Part connectionsParts[] = {
    connectionRows,
};
Page connectionsPage = {.title = "Connections"};

constexpr Part settingsParts[] = {
    allOffRows,
    Section("Look"),
    lookSettingRows,
    Section("Buttons"),
    Submenu("Buttons", buttonsPage).about("What opens the menu, and what each button does"),
    shortcutRows,
    Section("More"),
    slowMenuRows,
    Submenu("Connections", connectionsPage)
        .about("Apps and controllers that may use the menu, and asking for new versions"),
    Submenu("About", aboutPage).dotWhile(hasUpdate).about("The version of the menu and of the game"),
};

} // namespace

Page settingsTree = {.title = "Settings", .note = writeMenuVersion};

namespace {

constexpr ArrangedPage pages[] = {
    {buttonsPage, buttonsParts},
    {connectionsPage, connectionsParts},
    {settingsTree, settingsParts},
};

} // namespace

const ArrangedPages settingsPages = pages;
