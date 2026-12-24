#pragma once

#include "ol/ol.hpp"

/* Colours what the tyres of the player's vehicle throw up: smoke, but dust and spray too. */
namespace tyreSmoke {

extern int32_t color;

inline constexpr const char *colorNames[] = {
    "Natural", "Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Purple", "Pink", "Black", "Rainbow", nullptr,
};

inline constexpr auto needed = ol::listOf<menu::addresses::effects, menu::addresses::effectsByOwner,
                                          menu::values::effectColor, ol::natives::lastVehicle>;

} // namespace tyreSmoke

extern const ol::Feature tyreSmokeFeature;
