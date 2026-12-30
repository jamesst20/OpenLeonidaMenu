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

/* As a line of text, or as an instrument that is drawn. */
extern int32_t style;
extern const char *const styleNames[];

/* Both only for an instrument. */
extern int32_t size;
extern const char *const sizeNames[];
inline constexpr int32_t normalSize = 1;

extern int32_t colours;
extern const char *const colourNames[];

struct Speed {
    int32_t number;
    const char *unit; /* with a space before it */
};

/* As the speedometer shows it, or in km/h while that is off. */
Speed inUnit(float metresPerSecond);

void reset();

/* Call every frame. */
void draw();

} // namespace speedometer
