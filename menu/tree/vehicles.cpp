#include "tree/tree.hpp"

#include "misc/nearby_pages.hpp"
#include "vehicle/delivery.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/owned.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

constexpr Part getVehicleParts[] = {
    getVehicleRows,
    Submenu("When I get one", spawnOptionsPage),
    deleteSpawnRows,
};
Page getVehiclePage = {.title = "Get a vehicle"};

constexpr Part myVehiclesParts[] = {
    Submenu("Owned in the game", ownedVehiclesPage)
        .needs(needs<ownedVehiclesNeeds, Player::teleportNeeds, nearbyNeeds, natives::entityMove,
                     natives::vehicleOnGround>)
        .about("The vehicles that your phone lists"),
    deliveryRows,
    Section("Saved with this menu"),
    garageRows,
    Section("Personal vehicle"),
    personalVehicleRows,
    Section("Last car"),
    lastCarRows,
};
Page myVehiclesPage = {.title = "My vehicles"};

constexpr Part glowParts[] = {
    neonRows,
    carLookRows,
};
Page glowPage = {.title = "Lights & glow", .opened = showNeon, .hasFixedRows = true};

constexpr Part customizeParts[] = {
    customizeRows, Submenu("Lights & glow", glowPage), Section("License plate"), plateRows, Section("All at once"),
    maxOutRows,
};
Page customizePage = {.title = "Customize"};

constexpr Part handlingParts[] = {
    speedRows,
    driftRows,
    stickToGroundRows,
    handlingRows,
};
Page handlingPage = {.title = "Handling & speed"};

constexpr Part boostParts[] = {
    boostRows,
    stuntRows,
};
Page boostPage = {.title = "Boost, jump & fly"};

constexpr Part doorsParts[] = {
    doorAndLightRows,
    Section("Seats"),
    seatRows,
};
Page doorsPage = {.title = "Doors, lights & seats"};

constexpr Part fixParts[] = {
    cleanVehicleRows,
};
Page fixPage = {.title = "Fix & clean"};

constexpr Part helpParts[] = {
    drivingHelpRows,
    Section("Speedometer"),
    speedometerRows,
};
Page helpPage = {.title = "Driving help"};

constexpr Part troubleParts[] = {
    carWeaponRows, carForcefieldRows, crowdRows, troubleRows, Section("Break it"), breakVehicleRows,
};
Page troublePage = {.title = "Weapons & trouble"};

constexpr Part towingParts[] = {
    trailerRows,
    carryRows,
};
Page towingPage = {.title = "Towing & carrying"};

constexpr Part vehiclesParts[] = {
    quickFixRows,
    vehicleGodRows,
    Submenu("Get a vehicle", getVehiclePage),
    Submenu("My vehicles", myVehiclesPage),
    Submenu("Customize", customizePage),
    Submenu("Handling & speed", handlingPage),
    Submenu("Boost, jump & fly", boostPage),
    Submenu("Protection", protectionPage),
    Submenu("Doors, lights & seats", doorsPage),
    Submenu("Fix & clean", fixPage),
    Submenu("Driving help", helpPage),
    Submenu("Weapons & trouble", troublePage),
    Submenu("Towing & carrying", towingPage),
    Submenu("Vehicles near me", nearbyVehiclesPage).icon(icons::car),
};

} // namespace

Page vehiclesTree = {.title = "Vehicles"};

namespace {

constexpr ArrangedPage pages[] = {
    {getVehiclePage, getVehicleParts},
    {myVehiclesPage, myVehiclesParts},
    {glowPage, glowParts},
    {customizePage, customizeParts},
    {handlingPage, handlingParts},
    {boostPage, boostParts},
    {doorsPage, doorsParts},
    {fixPage, fixParts},
    {helpPage, helpParts},
    {troublePage, troubleParts},
    {towingPage, towingParts},
    {vehiclesTree, vehiclesParts},
};

} // namespace

const ArrangedPages vehiclesPages = pages;
