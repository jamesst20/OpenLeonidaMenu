#include "tree/tree.hpp"

#include "common/bring_vehicle.hpp"
#include "misc/nearby_pages.hpp"
#include "vehicle/delivery.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/heavy_car.hpp"
#include "vehicle/owned.hpp"
#include "vehicle/soft_body.hpp"
#include "vehicle/vehicle.hpp"
#include "vehicle/vehicle_card.hpp"

using namespace ol;

namespace {

constexpr Part getVehicleParts[] = {
    getVehicleRows,
    Submenu("When I get one", spawnOptionsPage)
        .about("Sit in it at once, a random colour, and what happens to the one before"),
    deleteSpawnRows,
};
Page getVehiclePage = {.title = "Get a vehicle"};

/* The player's own vehicles of all kinds: those that the menu keeps, the one used last, and those of the game. */
constexpr Part personalVehiclesParts[] = {
    Section("Kept by the menu"),
    keptVehicleRows,
    keepVehicleRows,
    Section("Last driven"),
    lastCarRows,
    Section("Garage of the game"),
    Submenu("Garage", ownedVehiclesPage)
        .needs(needs<ownedVehiclesNeeds, Player::teleportNeeds, nearbyNeeds, bringVehicleNeeds>)
        .about("The vehicles you own in the game, as your phone lists them"),
};
Page personalVehiclesPage = {
    .title = "My vehicles",
    .opened = openMyVehicles,
    .picture = [](const Item &row) { return myVehicleCard(row).picture(); },
    .facts = [](PictureFacts &out, const Item &row) { myVehicleCard(row).write(out); },
    .hasFixedRows = true,
};

constexpr Part glowParts[] = {
    neonRows,
    carLookRows,
};
Page glowPage = {.title = "Lights & glow", .opened = showNeon, .hasFixedRows = true};

constexpr Part customizeParts[] = {
    customizeRows,
    Submenu("Lights & glow", glowPage).about("Neon, tyre smoke and a see-through vehicle"),
    Section("License plate"),
    plateRows,
    Section("All at once"),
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
    carWeaponRows, carForcefieldRows, heavyCarRows,        crowdRows,
    softBodyRows,  troubleRows,       Section("Break it"), breakVehicleRows,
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
    deliveryRows,
    Submenu("Get a vehicle", getVehiclePage)
        .foundBy("spawn cars")
        .about("Any vehicle of the game, right in front of you"),
    Submenu("Garage", ownedVehiclesPage)
        .foundBy("my owned cars")
        .needs(needs<ownedVehiclesNeeds, Player::teleportNeeds, nearbyNeeds, bringVehicleNeeds>)
        .about("The vehicles you own in the game, as your phone lists them"),
    Submenu("My vehicles", personalVehiclesPage)
        .foundBy("my cars personal saved")
        .id("personal_vehicles")
        .about("Those the menu keeps for you, the last one you drove, and your garage"),
    Submenu("Customize", customizePage).about("Parts, paint, wheels, lights and the license plate"),
    Submenu("Handling & speed", handlingPage).about("Faster, more grip, better brakes, or made to drift"),
    Submenu("Boost, jump & fly", boostPage).about("Nitro, jumps, tricks, and driving in the air or on water"),
    Submenu("Protection", protectionPage).about("No dents, no flat tyres, and never out of fuel"),
    Submenu("Doors, lights & seats", doorsPage).about("Also windows, the engine, the alarm and the siren"),
    Submenu("Fix & clean", fixPage).about("Repair the engine, fill it up, or wash it"),
    Submenu("Driving help", helpPage).about("Let the game drive, a speed limiter and a speedometer"),
    Submenu("Weapons & trouble", troublePage).about("Shoot from your vehicle, push others away, or break it"),
    Submenu("Towing & carrying", towingPage).about("Trailers, and a vehicle that comes along with yours"),
    Submenu("Vehicles near me", nearbyVehiclesPage)
        .foundBy("nearby cars")
        .icon(icons::car)
        .about("Stop them, repaint them, blow them up and more"),
};

} // namespace

Page vehiclesTree = {.title = "Vehicles"};

namespace {

constexpr ArrangedPage pages[] = {
    {getVehiclePage, getVehicleParts},
    {personalVehiclesPage, personalVehiclesParts},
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
