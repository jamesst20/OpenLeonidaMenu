#include "quick/quick.hpp"

#include "self/self.hpp"
#include "teleport/teleport.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

bool easyMode;

namespace {

void healAndRepair() {
    const Player player = Player::current();
    player.heal();
    player.refillArmour(); /* only what the player wears */
    if (const Vehicle vehicle = player.lastVehicle()) {
        repairVehicle(vehicle);
    }
}

constexpr Setting settings[] = {
    {"easy_mode", easyMode, false},
};

constexpr Item items[] = {
    Toggle("Easy mode", easyMode)
        .icon(icons::heart)
        .needs(needs<Entity::invincibleNeeds, Player::wantedNeeds, menu::natives::policeActive,
                     menu::natives::pedInfiniteAmmo, menu::natives::pedInfiniteClip>)
        .about("God mode, never wanted, infinite ammo and no reload, all at once"),
    Action("Heal and repair", healAndRepair)
        .icon(icons::wrench)
        .needs(needs<Person::healthNeeds, Person::armourNeeds, Vehicle::repairNeeds>)
        .about("Heals you, fills the armour you wear and repairs your vehicle"),
    Action("Go to destination", toDestination)
        .icon(icons::pin)
        .needs(needs<Player::teleportNeeds, menu::addresses::waypoint, menu::addresses::mapMarks,
                     menu::addresses::mapMarkFollowed>)
        .about("To your waypoint or, without one, to the objective"),
};

} // namespace

const Feature quickFeature = {.settings = settings};

const Page quickPage = {.title = "Quick Access", .items = items};
