#pragma once

#include "vehicle/shell.hpp"

#include "ol/ol.hpp"

/* The player's vehicle as a sofa, a phone booth or something else. */
namespace disguise {

extern int32_t choice;
extern const char *const names[];

extern int32_t height; /* centimetres above where it stands on the ground */
inline constexpr ol::IntRange heightRange = {.min = -100, .max = 200, .step = 10, .initial = 0};

inline constexpr auto needs = ol::listOf<Shell::needs, ol::natives::pedVehicle>;

} // namespace disguise

extern const ol::Feature disguiseFeature;
