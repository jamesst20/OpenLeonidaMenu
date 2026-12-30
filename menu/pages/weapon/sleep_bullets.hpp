#pragma once

#include "common/entity_data.hpp"

#include "ol/ol.hpp"

/* Bullets that knock people out at the first hit, and never kill them. The stun bullet is another one next to that of
 * the gun, and silent shots only make people trip. */
extern bool sleepBullets;
extern const ol::Feature sleepBulletsFeature;

inline constexpr auto sleepBulletNeeds =
    ol::listOf<menu::addresses::personDamage, menu::addresses::damageRulesMake, menu::values::damageRules,
               menu::values::damageRuleFlags, menu::addresses::damageHistory, menu::values::damageHits,
               menu::values::damageHitCount, menu::addresses::damageKind, menu::addresses::gameTime,
               menu::natives::pedKnockOut, menu::natives::pedIsKnockedOut, ol::nearbyNeeds, ol::values::entityId>;
