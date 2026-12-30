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
    Submenu("Buttons", buttonsPage),
    shortcutRows,
    Section("More"),
    slowMenuRows,
    Submenu("Connections", connectionsPage),
    Submenu("About", aboutPage),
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
