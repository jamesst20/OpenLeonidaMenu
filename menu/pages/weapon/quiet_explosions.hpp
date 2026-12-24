#pragma once

#include "ol/ol.hpp"

/* Explosions that only do harm, on the Bullets page */
extern const ol::Feature quietExplosionsFeature;
extern bool noExplosionEffects;
extern bool noExplosionShake;

inline constexpr auto explosionNeeds = ol::listOf<menu::addresses::explosionKinds>;
