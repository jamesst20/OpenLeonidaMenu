#include "tree/tree.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Submenu("Quick access", quickAccessPage).icon(icons::star),
    Submenu("Player", playerTree).icon(icons::heart),
    Submenu("Police & stealth", policeTree).icon(icons::policeStation),
    Submenu("Vehicles", vehiclesTree).icon(icons::car),
    Submenu("Weapons", weaponsTree).icon(icons::gun),
    Submenu("Teleport", teleportTree).icon(icons::pin),
    Submenu("World", worldTree).icon(icons::umbrella),
    Submenu("People", peopleTree).icon(icons::people),
    Submenu("Clothes & looks", looksTree).icon(icons::hanger),
    Submenu("Animations", animationsTree).icon(icons::person),
    Submenu("Story & progress", storyTree).icon(icons::trophy),
    Submenu("Objects & effects", objectsTree).icon(icons::backpack),
    Submenu("Screen & sound", screenTree).icon(icons::screen),
    Submenu("Settings", settingsTree).icon(icons::toolbox),
};

} // namespace

const Page mainPage = {.title = "Main Menu", .items = items};

void arrangePages() {
    constexpr const ArrangedPages *all[] = {
        &playerPages, &policePages, &vehiclesPages,   &weaponsPages, &teleportPages, &worldPages,    &peoplePages,
        &looksPages,  &storyPages,  &animationsPages, &objectsPages, &screenPages,   &settingsPages,
    };
    arrange(all);
}
