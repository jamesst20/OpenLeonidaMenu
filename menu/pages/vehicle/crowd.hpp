#pragma once

#include "ol/ol.hpp"

/* What the player's vehicle does to the others around it. Shown on several pages. */
namespace crowd {

extern bool magnet;
extern bool pinball;
extern bool forcefield;
extern bool collisionBomb;
extern bool carrying;
extern bool noContact;

/* Call when the menu starts. */
void reset();

/* Call every frame. */
void update();

} // namespace crowd

inline constexpr auto crowdNeeds = ol::listOf<ol::nearbyNeeds, ol::Entity::velocityNeeds>;
inline constexpr auto noContactNeeds =
    ol::listOf<ol::nearbyNeeds, menu::natives::entityPassThrough, menu::natives::entityPassThroughNone>;
