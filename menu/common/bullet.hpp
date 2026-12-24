#pragma once

#include "ol/ol.hpp"

/* A shot from one place to another that counts as the player's. The weapon must be one that the game has loaded, like
 * the one the player holds. */
void fireBullet(const ol::Vec3 &from, const ol::Vec3 &to, ol::Weapon weapon, int32_t damage);

/* Whether the game knows the weapon well enough to shoot with it. */
bool canFire(ol::Weapon weapon);

inline constexpr auto bulletNeeds = ol::listOf<menu::natives::bullet>;
