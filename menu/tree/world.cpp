#include "tree/tree.hpp"

#include "world/world.hpp"

using namespace ol;

namespace {

constexpr Part streetsParts[] = {
    trafficDensityRows, densityRows,
    Section("Traffic"), trafficRows,
    Section("People"),  Submenu("Protect people", pedGodPage).about("Nothing hurts those you choose"),
};
Page streetsPage = {.title = "Traffic & people"};

constexpr Part gravityParts[] = {
    gravityRows,
    Section("Black hole"),
    blackHoleRows,
};
Page gravityPage = {.title = "Gravity & black hole"};

constexpr Part skyParts[] = {
    skyRows,
    lightningRows,
    blackoutRows,
};
Page skyPage = {.title = "Sky & lightning"};

constexpr Part chaosParts[] = {
    chaosRows,
    Section("Big bangs"),
    bigBangRows,
};
Page chaosPage = {.title = "Chaos"};

constexpr Part zombiesParts[] = {
    zombieRows,
};
Page zombiesPage = {.title = "Zombies"};

constexpr Part worldParts[] = {
    Submenu("Weather", weatherPage).about("Pick it, keep it, and set snow, wind and fog"),
    Submenu("Time & slow motion", timePage).about("Set the clock, stop it, or slow everything down"),
    Submenu("Water", waterPage).about("Waves, colour and height of the sea"),
    Submenu("Traffic & people", streetsPage).about("How many there are, and how they behave"),
    Submenu("Gravity & black hole", gravityPage).about("Weaker or none, and a hole that pulls everything in"),
    Submenu("Sky & lightning", skyPage).about("Meteors, fireworks, lightning and a blackout"),
    Submenu("Chaos", chaosPage).about("Random trouble, wild people and big explosions"),
    Submenu("Zombies", zombiesPage).about("The people around you become zombies"),
    Submenu("Clear the area", clearPage).about("Remove people, vehicles or objects around you"),
    masterKeyRows,
};

} // namespace

Page worldTree = {.title = "World"};

namespace {

constexpr ArrangedPage pages[] = {
    {streetsPage, streetsParts}, {gravityPage, gravityParts}, {skyPage, skyParts},
    {chaosPage, chaosParts},     {zombiesPage, zombiesParts}, {worldTree, worldParts},
};

} // namespace

const ArrangedPages worldPages = pages;
