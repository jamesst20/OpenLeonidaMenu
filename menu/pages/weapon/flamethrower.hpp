#pragma once

#include "ol/ol.hpp"

/* Fire from the player's hands, on the Bullets page */
extern const ol::Feature flamethrowerFeature;
extern bool flamethrower;

inline constexpr auto flamethrowerNeeds =
    ol::listOf<ol::cameraRayNeeds, ol::particleNeeds, ol::natives::particleStartAt, ol::natives::pedExplosion,
               menu::natives::entityBurn, menu::natives::entityBurning>;
