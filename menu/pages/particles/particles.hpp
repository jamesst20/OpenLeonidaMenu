#pragma once

#include "ol/ol.hpp"

extern const ol::Page particlesPage;
extern const ol::Feature particlesFeature;

inline constexpr ol::Particle cashBurst = {.effect = 0x9ba6bac9, .file = 0x4f527c3c};
inline constexpr ol::Particle bloodMist = {.effect = 0xa2657aa3, .file = 0xa2d6e714};

/* Fire on the player's head and hands, and on the wheels. */
extern bool ghostRider;
