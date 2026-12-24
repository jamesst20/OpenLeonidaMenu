#pragma once

#include "ol/ol.hpp"

inline constexpr int32_t mostInSlot = 4352; /* parts in the game */

/* For a list of parts that is needed only for a moment. The next one who needs such a list writes over it. */
extern ol::VehiclePart partRoom[mostInSlot];
