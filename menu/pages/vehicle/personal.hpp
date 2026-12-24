#pragma once

#include "ol/ol.hpp"

/* The player's own vehicle: the game keeps it, and it has a mark on the map. */
namespace personal {

/* The one the player is in or used last. */
void choose();

void bring();

/* Takes the mark off the map. The vehicle stays where it is. */
void forget();

} // namespace personal

extern const ol::Feature personalFeature;

inline constexpr auto personalNeeds =
    ol::listOf<ol::natives::entityKeep, menu::natives::markAddFor, menu::natives::markName, menu::natives::markRemove>;
