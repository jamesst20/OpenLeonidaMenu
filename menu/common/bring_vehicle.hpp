#pragma once

#include "ol/ol.hpp"

/* Puts a vehicle in front of the player, or at a free place close by, on its wheels. Tells the player when there is no
 * room, and leaves the one they are in. */
void bringVehicle(const ol::Vehicle &vehicle);

inline constexpr auto bringVehicleNeeds = ol::listOf<ol::vehicleRoomNeeds, ol::natives::entitySetPosition,
                                                     ol::Entity::velocityNeeds, ol::natives::entitySpin>;
