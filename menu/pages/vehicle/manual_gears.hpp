#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* The player changes the gears with the D-pad. */
extern const Rows manualGearsRows;
extern const ol::Feature manualGearsFeature;

namespace manualGears {

/* The vehicle that the player drives with the accelerator, or an empty one. Not while something else drives it. */
ol::Vehicle drivenVehicle();

inline constexpr auto drivenNeeds = ol::listOf<menu::natives::pedSeat>;

/* Whether the player changed to a lower gear in this frame. For features that come after this one. */
bool wentDown();

} // namespace manualGears
