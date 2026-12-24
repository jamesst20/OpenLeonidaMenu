#pragma once

#include "common/bullet.hpp"

/* Bullets of another weapon and rockets that follow the camera, on the Bullets page */
extern const ol::Feature specialBulletsFeature;

extern int32_t bulletType; /* 0 is the gun's own */
extern const char *const bulletTypeNames[];
extern bool guidedRockets;

inline constexpr auto specialBulletNeeds = ol::listOf<bulletNeeds, menu::addresses::weaponFind>;
inline constexpr auto guidedRocketNeeds =
    ol::listOf<ol::cameraRayNeeds, ol::addresses::entityObject, ol::addresses::entityHandle,
               menu::addresses::projectiles, ol::natives::entitySetVelocity>;
