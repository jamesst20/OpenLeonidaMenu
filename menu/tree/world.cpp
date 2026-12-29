#include "tree/tree.hpp"

#include "world/world.hpp"

using namespace ol;

namespace {

constexpr Part streetsParts[] = {
    trafficDensityRows, densityRows,       Section("Traffic"),
    trafficRows,        Section("People"), Submenu("Protect people", pedGodPage),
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
    Submenu("Weather", weatherPage),
    Submenu("Time & slow motion", timePage),
    Submenu("Water", waterPage),
    Submenu("Traffic & people", streetsPage),
    Submenu("Gravity & black hole", gravityPage),
    Submenu("Sky & lightning", skyPage),
    Submenu("Chaos", chaosPage),
    Submenu("Zombies", zombiesPage),
    Submenu("Clear the area", clearPage),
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
