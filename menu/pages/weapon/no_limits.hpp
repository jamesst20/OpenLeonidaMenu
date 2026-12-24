#pragma once

#include "ol/ol.hpp"

/* Guns that work where the game does not want them to, and on whom it protects. */
extern bool shootAnywhere;
extern bool hurtProtected;
extern const ol::Feature noLimitsFeature;

/* For somebody who is shot without being aimed at. Does nothing while hurtProtected is off. */
void takeProtection(const ol::Entity &target);

inline constexpr auto shootAnywhereNeeds =
    ol::listOf<menu::natives::pedFlag, ol::natives::pedSetFlag, menu::natives::pedWeaponsForbidden,
               menu::natives::pedAllowWeapons, menu::natives::pedForbidWeapons, menu::natives::interiorAt,
               menu::natives::playerHasControl, menu::addresses::placeRules, menu::addresses::aimRules>;
inline constexpr auto hurtProtectedNeeds =
    ol::listOf<ol::cameraRayNeeds, menu::natives::pedShooting, menu::natives::entityVulnerable,
               menu::natives::entitySetVulnerable, menu::natives::entityProofs, menu::natives::entitySetProofs>;
