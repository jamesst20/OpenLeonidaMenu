#pragma once

#include "ol/ol.hpp"

/* Light below a vehicle in every colour, also for one that can wear no neon. */
namespace rainbowNeon {

extern int32_t speed;
extern const char *const speedNames[];

/* Call every frame. */
void update(const ol::Vehicle &vehicle);

} // namespace rainbowNeon
