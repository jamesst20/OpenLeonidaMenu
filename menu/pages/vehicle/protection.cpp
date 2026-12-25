#include "vehicle/crowd.hpp"
#include "vehicle/theft.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

bool godMode;
bool noDents;
bool bulletproofTyres;
bool infiniteFuel;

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
    {noDents, applyNoDents},
    {bulletproofTyres, [](const Entity &vehicle, bool on) { menu::natives::vehicleTyresBurst.call(vehicle, !on); }},
    {infiniteFuel, applyFuel},
};

void frame() {
    const Vehicle vehicle = Player::current().vehicle();
    for (EntitySwitch &each : switches) {
        each.update(vehicle);
    }
}

const Setting settings[] = {
    {"vehicle_god_mode", godMode, false},         {"no_visual_damage", noDents, false},
    {"car_forcefield", crowd::forcefield, false}, {"bulletproof_tyres", bulletproofTyres, false},
    {"infinite_fuel", infiniteFuel, false},
};

constexpr Item items[] = {
    Toggle("God mode", godMode)
        .needs(needs<natives::entityInvincible>)
        .about("The vehicle you are in cannot be damaged"),
    Toggle("No visual damage", noDents)
        .needs(needs<menu::natives::vehicleDents, menu::natives::vehicleSolid, menu::natives::vehicleBreakable,
                     menu::natives::vehicleSolidParts, menu::natives::vehicleSoft>)
        .about("No dents, and no parts that fall off"),
    Toggle("Car forcefield (keep speed)", crowd::forcefield)
        .needs(needs<crowdNeeds>)
        .about("Vehicles in front of you fly out of the way while you drive"),
    Toggle("Bulletproof tyres", bulletproofTyres).needs(needs<menu::natives::vehicleTyresBurst>),
    Toggle("Infinite fuel", infiniteFuel).needs(needs<natives::vehicleSetFuel>),
    Toggle("Auto flip", autoFlip)
        .needs(needs<uprightNeeds>)
        .about("Puts your vehicle on its wheels when it lies on its side or roof"),
    Section("Stealing"),
    Toggle("Remove tracker (no police)", noTracker)
        .needs(needs<Vehicle::partNeeds>)
        .about("The police cannot find a stolen car by its tracker"),
    Action("Remove trackers on nearby cars", removeNearbyTrackers)
        .needs(needs<Vehicle::partNeeds, nearbyNeeds>)
        .about("All vehicles within 150 m, and the one you are in"),
    Toggle("Steal locked cars", opensLocked)
        .needs(needs<openNeeds>)
        .about("Locked vehicles within 12 m open for you; Off locks them again"),
};

} // namespace

/* The game does not repair a vehicle that cannot be damaged, so a repair ends that. */
void repairVehicle(const Vehicle &vehicle) {
    vehicle.repair();
    if (godMode) {
        vehicle.setInvincible(true);
    }
}

const Feature protectionFeature = {.settings = settings, .frame = frame};

const Page protectionPage = {.title = "Protection", .items = items};
