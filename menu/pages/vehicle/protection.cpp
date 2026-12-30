#include "vehicle/crowd.hpp"
#include "vehicle/soft_body.hpp"
#include "vehicle/theft.hpp"
#include "vehicle/tow_hook.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

bool noVisualDamage;

namespace {

bool godMode;
bool bulletproofTyres;
bool infiniteFuel;
bool repairsOnEntering;
bool fillsOnEntering;
bool washesOnEntering;

void applyNoDents(const Entity &vehicle, bool on) {
    menu::natives::vehicleDents.call(vehicle, !on);
    menu::natives::vehicleSolid.call(vehicle, on);
    menu::natives::vehicleBreakable.call(vehicle, !on);
    menu::natives::vehicleSolidParts.call(vehicle, on);
    menu::natives::vehicleSoft.call(vehicle, !on);
}

void applyFuel(const Entity &vehicle, bool on) {
    if (on) {
        vehicle.asVehicle().setFuel(1.0F);
    }
}

EntitySwitch switches[] = {
    {godMode, [](const Entity &vehicle, bool on) { vehicle.setInvincible(on); }},
    {noVisualDamage, applyNoDents},
    {bulletproofTyres, [](const Entity &vehicle, bool on) { menu::natives::vehicleTyresBurst.call(vehicle, !on); }},
    {infiniteFuel, applyFuel},
};

void frame() {
    const Vehicle vehicle = Player::current().vehicle();
    for (EntitySwitch &each : switches) {
        each.update(vehicle);
    }
}

constexpr Events events = {
    .vehicleEntered =
        [](const Vehicle &vehicle) {
            if (repairsOnEntering) {
                repairVehicle(vehicle);
            }
            if (fillsOnEntering) {
                vehicle.setFuel(1.0F);
            }
            if (washesOnEntering) {
                vehicle.wash();
            }
        },
};

const Setting settings[] = {
    {"vehicle_god_mode", godMode, false},         {"no_visual_damage", noVisualDamage, false},
    {"car_forcefield", crowd::forcefield, false}, {"bulletproof_tyres", bulletproofTyres, false},
    {"infinite_fuel", infiniteFuel, false},       {"repair_on_entering", repairsOnEntering, false},
    {"fill_on_entering", fillsOnEntering, false}, {"wash_on_entering", washesOnEntering, false},
};

constexpr Item items[] = {
    Toggle("No visual damage", noVisualDamage)
        .needs(needs<menu::natives::vehicleDents, menu::natives::vehicleSolid, menu::natives::vehicleBreakable,
                     menu::natives::vehicleSolidParts, menu::natives::vehicleSoft>)
        .disabledFor([] { return softBody::isOn() ? "Turn off \"Extreme crash damage\" first" : nullptr; })
        .about("No dents, and no parts that fall off"),
    Toggle("Bulletproof tyres", bulletproofTyres)
        .needs(needs<menu::natives::vehicleTyresBurst>)
        .about("Nothing can burst them"),
    Toggle("Infinite fuel", infiniteFuel)
        .needs(needs<natives::vehicleSetFuel>)
        .about("The tank or charge never gets empty"),
    Toggle("Flip upright by itself", autoFlip)
        .foundBy("auto")
        .needs(needs<uprightNeeds>)
        .about("Puts your vehicle on its wheels when it lies on its side or roof"),
    Toggle("Tow hook never lets go", holdsTow)
        .foundBy("unbreakable tow truck trailer")
        .needs(needs<towHookNeeds>)
        .about("What you tow stays on, also a trailer, until you let go of it yourself"),
    Section("When you get in a vehicle"),
    Toggle("Repair it when I get in", repairsOnEntering)
        .needs(needs<Vehicle::repairNeeds>)
        .about("Every vehicle is as good as new, also one you take from the street"),
    Toggle("Fill it up when I get in", fillsOnEntering)
        .needs(needs<natives::vehicleSetFuel>)
        .about("A full tank or charge; Infinite fuel keeps it full as you drive"),
    Toggle("Wash it when I get in", washesOnEntering)
        .needs(needs<natives::vehicleWash>)
        .about("Every vehicle you get in is clean"),
};

constexpr Item stealItems[] = {
    Toggle("Steal locked vehicles", opensLocked)
        .foundBy("cars")
        .needs(needs<openNeeds>)
        .about("Those within 12 m open and start without hacking; Off locks them again"),
    Toggle("No police tracker", noTracker)
        .needs(needs<Vehicle::partNeeds>)
        .about("The police cannot find the vehicle you drive by its tracker"),
    Action("Remove trackers nearby", removeNearbyTrackers)
        .needs(needs<Vehicle::partNeeds, nearbyNeeds>)
        .about("From all vehicles within 150 m, and the one you are in"),
};

constexpr Item vehicleGodItems[] = {
    Toggle("God mode", godMode)
        .needs(needs<natives::entityInvincible>)
        .about("The vehicle you are in cannot be damaged"),
};

constexpr Item carForcefieldItems[] = {
    Toggle("Vehicle forcefield", crowd::forcefield)
        .foundBy("car force field")
        .needs(needs<crowdNeeds>)
        .about("Vehicles in front of you fly out of the way while you drive"),
};

} // namespace

/* The game does not repair a vehicle that cannot be damaged, so a repair ends that. */
void repairVehicle(const Vehicle &vehicle) {
    vehicle.repair();
    if (godMode) {
        vehicle.setInvincible(true);
    }
}

const Feature protectionFeature = {.settings = settings, .frame = frame, .events = &events};

const Page protectionPage = {.title = "Protection", .items = items};

const Rows stealRows = stealItems;
const Rows vehicleGodRows = vehicleGodItems;
const Rows carForcefieldRows = carForcefieldItems;
