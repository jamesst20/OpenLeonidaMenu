#pragma once

#include "ol/ol.hpp"

/* The player's own vehicle as a plane: any that has a driver, but is no aircraft. */
namespace planeFlight {

/* Call every frame with the vehicle that should do it. Returns false while it drives as always. */
bool update(const ol::Vehicle &vehicle, float topSpeed);

/* Call it when there is no such vehicle, or when the flying is switched off. */
void end();

/* Then nothing else should turn the vehicle or use its buttons. */
bool isFlying();

inline constexpr auto needed = ol::listOf<ol::Entity::velocityNeeds, ol::natives::entitySpin, ol::natives::entityHeight,
                                          ol::natives::surfaceHeight, menu::natives::pedSeat>;

} // namespace planeFlight
