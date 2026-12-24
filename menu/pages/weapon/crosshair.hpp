#pragma once

#include "ol/ol.hpp"

/* Crosshair style, on the first page of the Weapon Menu */
extern const ol::Feature crosshairFeature;
extern const char *const crosshairNames[];
extern int32_t crosshair;

inline constexpr auto crosshairNeeds = ol::listOf<menu::addresses::weaponFind, ol::natives::pedCurrentWeapon>;
