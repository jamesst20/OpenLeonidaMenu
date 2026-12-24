#pragma once

#include "common/bullet.hpp"

/* What the player's vehicle fires while R3 is held. */
namespace carWeapons {

extern int32_t weapon;
extern const char *const weaponNames[];

/* Call every frame. */
void update();

inline constexpr auto needed =
    ol::listOf<ol::rayNeeds, ol::particleNeeds, bulletNeeds, ol::Entity::velocityNeeds, ol::natives::pedExplosion,
               ol::natives::particleStartAt, ol::natives::particlePlace, ol::natives::entityHeight,
               ol::natives::surfaceHeight, menu::addresses::weaponFind, menu::natives::entityBurn,
               menu::natives::light>;

} // namespace carWeapons
