#pragma once

#include "ol/ol.hpp"

extern const ol::Page weaponsPage;
extern const ol::Feature weaponsFeature;

/* Aimbot and recoil */
extern const ol::Page aimbotPage;
extern const ol::Feature aimbotFeature;

bool isGun(ol::Weapon weapon);
bool isPlayerShooting();

/* What needs to find a target. */
inline constexpr auto targetNeeds = ol::listOf<ol::nearbyNeeds, ol::cameraRayNeeds, ol::natives::entityHealth,
                                               menu::natives::pedGroup, ol::natives::pedVehicle>;
inline constexpr auto aimbotNeeds = ol::listOf<targetNeeds, menu::natives::cameraAim>;

/* What needs to know where a shot ends. */
inline constexpr auto shotNeeds = ol::listOf<ol::cameraRayNeeds, menu::natives::pedShooting>;
