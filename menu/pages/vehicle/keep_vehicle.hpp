#pragma once

#include "misc/mission_list.hpp"
#include "vehicle/owned.hpp"

#include "ol/ol.hpp"

/* Makes the vehicle that the player sits in one of those they own, as if they had bought it. The game does the work and
 * saves it. Nothing here writes to the list of the vehicles. */
extern const ol::Item keepVehicleRow;
extern const ol::Feature keepVehicleFeature;

/* Whether it was added like that, and not by the game. */
bool isKeptByMenu(const OwnedVehicle &vehicle);

/* Where the script begins that says why a vehicle cannot be the player's own, or 0 while there is none. */
uintptr_t vehicleCheckCode();

/* For a row with such a vehicle: the player no longer owns it. */
void giveUpVehicle(const ol::Item &row);

inline constexpr auto keepVehicleNeeds =
    ol::listOf<ownedVehiclesNeeds, ol::scriptObjectNeeds, missionNeeds, ol::natives::wantedLevel,
               menu::natives::vehicleItem, menu::natives::itemVariant, menu::values::garagePlaces,
               menu::values::garageUsed, menu::values::garageAdd, menu::values::garageRemove,
               menu::values::garageCheck>;
