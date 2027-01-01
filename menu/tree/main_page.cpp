#include "tree/tree.hpp"

#include "about/about.hpp"
#include "mods/mods.hpp"

using namespace ol;

namespace {

constexpr Item items[] = {
    Submenu("Quick access", quickAccessPage)
        .icon(icons::star)
        .about("What is on now, what you used last, and rows you added"),
    Submenu("Player", playerTree).icon(icons::heart).about("Health, food, running, flying and powers"),
    Submenu("Police & stealth", policeTree)
        .icon(icons::policeStation)
        .about("Wanted level, and how well others see and hear you"),
    Submenu("Vehicles", vehiclesTree).foundBy("cars").icon(icons::car).about("Get, change, fix and drive them"),
    Submenu("Weapons", weaponsTree).icon(icons::gun).about("Get and change guns, aim better and shoot more"),
    Submenu("Teleport", teleportTree).icon(icons::pin).about("Your own places, the map, buildings and collectibles"),
    Submenu("World", worldTree).icon(icons::umbrella).about("Weather, time, water, traffic and gravity"),
    Submenu("People", peopleTree).icon(icons::people).about("Bodyguards, enemies and the people near you"),
    Submenu("Clothes & looks", looksTree)
        .icon(icons::hanger)
        .about("Outfits, hair, face, tattoos, or be somebody else"),
    Submenu("Animations", animationsTree).icon(icons::person).about("Dances, moves, and things to do with somebody"),
    Submenu("Story & progress", storyTree).icon(icons::trophy).about("Missions, money, and what stays in your save"),
    Submenu("Objects & effects", objectsTree)
        .icon(icons::backpack)
        .about("Add, move and remove objects, and make fire and smoke"),
    Submenu("Screen & sound", screenTree).icon(icons::screen).about("Camera, map, picture, radio and your own music"),
    Submenu("Mods", modsPage)
        .foundBy("vimodloader pc")
        .icon(icons::laptop)
        .shownWhile(Companion::isThere)
        .about("Mods that were made for the PC version, and their settings"),
    Submenu("Settings", settingsTree).icon(icons::gear).dotWhile(hasUpdate).about("How the menu looks and works"),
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
