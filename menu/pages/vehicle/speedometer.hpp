#pragma once

#include "ol/ol.hpp"

namespace speedometer {

extern int32_t unit;
extern const char *const unitNames[];

extern int32_t place;
extern const char *const placeNames[];

/* Moves it up, or down when it is negative. */
extern int32_t height;
inline constexpr ol::IntRange heights = {.min = -10, .max = 10, .step = 1, .initial = 0};

/* Call every frame. */
void draw();

} // namespace speedometer
