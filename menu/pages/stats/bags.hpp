#pragma once

#include "ol/ol.hpp"

/* Bags of cash that the player drops, and picks up again by walking to them. */
namespace bags {

/* Puts one in front of the player. */
void drop(int32_t cash);

/* Takes a bag that the player stands at out of the world, and returns the cash in it, or 0. */
int32_t pickUp();

} // namespace bags

inline constexpr auto bagNeeds =
    ol::listOf<ol::propNeeds, ol::natives::entityKeep, ol::Entity::removeNeeds, ol::Entity::moveNeeds>;
