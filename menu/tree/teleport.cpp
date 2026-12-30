#include "tree/tree.hpp"

#include "teleport/locations.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

constexpr Part teleportParts[] = {
    teleportRows,
    Submenu("My places", placesPage).about("Go to a place you saved, or save the one where you are").foundBy("saved"),
    Section("Go to"),
    Submenu("Nearest on the map", mapLocationsPage)
        .about("Everything the game shows on your map, with the nearest first"),
    Submenu("Places", locationsPage).about("Shops, food, sport, garages, hotels and more, by kind"),
    Submenu("Inside buildings", buildingsPage)
        .about("Bases, offices, clubs and caves, also where the doors are locked"),
    Submenu("Collectibles", collectiblesPage).about("What there is to find, one place after the other"),
    Submenu("Jumps & sights", sightsPage)
        .about("Stunt jumps, knife flights, base jumps, statues, wrecks and viewpoints"),
    Submenu("Hidden maps", hiddenMapsPage).about("Places that the game only shows in some missions"),
    Submenu("Vehicles", toVehiclesPage)
        .foundBy("cars")
        .about("Puts you in the nearest vehicle, your last one or a personal one"),
    Submenu("Forward & up", heightPage)
        .foundBy("steps wall")
        .about("Through a wall, high into the air, or up to space"),
    Section("Options"),
    autoTeleportRows,
};

} // namespace

Page teleportTree = {.title = "Teleport"};

namespace {

constexpr ArrangedPage pages[] = {
    {teleportTree, teleportParts},
};

} // namespace

const ArrangedPages teleportPages = pages;
