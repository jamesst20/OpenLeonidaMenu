#pragma once

#include "vehicle/vehicle_card.hpp"

#include "ol/ol.hpp"

/* The player's own vehicle: the game keeps it, and it has a mark on the map. The settings remember what it is. */
namespace personal {

/* The one the player is in or used last. */
void choose();

/* Puts it in front of the player. When it is gone, such as after a restart, they get the same one anew. */
void bring();

/* Takes the mark off the map, and out of the settings. The vehicle stays where it is. */
void forget();

/* Whether this one is it. */
bool isIt(const ol::Vehicle &other);

/* What it is, also while it is gone. */
VehicleCard card();
inline constexpr VehicleCardSource cardSource = {card};

} // namespace personal

extern const ol::Feature personalFeature;

inline constexpr auto personalNeeds =
    ol::listOf<ol::natives::entityKeep, menu::natives::markAddFor, menu::natives::markName, menu::natives::markRemove>;
