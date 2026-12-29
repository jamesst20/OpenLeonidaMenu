#include "tree/tree.hpp"

#include "teleport/locations.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

constexpr Part myPlacesParts[] = {
    myPlaceRows,
};
Page myPlacesPage = {.title = "My places"};

constexpr Part teleportParts[] = {
    teleportRows,
    Submenu("My places", myPlacesPage),
    Section("Go to"),
    Submenu("Nearest on the map", mapLocationsPage)
        .about("Everything the game shows on your map, with the nearest first"),
    Submenu("Places", locationsPage),
    Submenu("Inside buildings", buildingsPage)
        .about("Bases, offices, clubs and caves, also where the doors are locked"),
    Submenu("Collectibles", collectiblesPage),
    Submenu("Jumps & sights", sightsPage),
    Submenu("Hidden maps", hiddenMapsPage).about("Places that the game only shows in some missions"),
    Submenu("Vehicles", toVehiclesPage),
    Submenu("A few steps", heightPage),
    Section("Options"),
    autoTeleportRows,
};

} // namespace

Page teleportTree = {.title = "Teleport"};

namespace {

constexpr ArrangedPage pages[] = {
    {myPlacesPage, myPlacesParts},
    {teleportTree, teleportParts},
};

} // namespace

const ArrangedPages teleportPages = pages;
