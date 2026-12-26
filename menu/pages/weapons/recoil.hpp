#pragma once

#include "common/camera_shake.hpp"
#include "weapons/weapons.hpp"

/* Recoil, on the Aimbot page */
extern const ol::Feature recoilFeature;
extern bool noRecoil;
extern bool noSway;

inline constexpr auto recoilNeeds = ol::listOf<menu::addresses::recoilOn, menu::natives::pedShooting, shakeNeeds>;
