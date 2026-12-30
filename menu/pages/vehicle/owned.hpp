#pragma once

#include "common/fixed_list.hpp"

#include "ol/ol.hpp"

/* A vehicle that the player owns in the game, such as those that the phone lists. */
struct OwnedVehicle {
    static constexpr int32_t most = 40;

    uint32_t id = 0;
    uint32_t nameKey = 0; /* for gameText, and the same as VehicleInfo::textKey */
    uint32_t user = 0;    /* Jason or Lucia, or 0 */
    bool isInGarage = false;
};

FixedList<OwnedVehicle, OwnedVehicle::most> ownedVehicles();

/* Whether the game keeps them as this menu knows it, and not more than fit in the list. */
bool canReadOwnedVehicles();

/* Whether a vehicle in the world could be one of them. The game's list has no handles, so one of the same model as one
 * that is not in the garage counts too. */
bool mayBeOwned(const ol::Vehicle &vehicle);

inline constexpr auto ownedVehiclesNeeds =
    ol::listOf<menu::addresses::ownedVehicles, menu::addresses::mapMarks, menu::addresses::scriptMemory>;

/* In the player's language when the game has it loaded, or else in English. Or nullptr. */
const char *nameOf(const OwnedVehicle &vehicle);

/* Those on the map, to go to or to bring, and those in the garage */
extern ol::Page ownedVehiclesPage;
extern const ol::Feature ownedVehiclesFeature;
