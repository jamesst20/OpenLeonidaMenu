#pragma once

#include "ol/ol.hpp"

/* A free place for a vehicle near the player, in front of them when there is room. It faces where the player looks.
 * Returns false when there is none. `ignored` does not count as something in the way. */
bool findRoomForVehicle(const ol::Player &player, const ol::Entity &ignored, ol::Vec3 &place);

/* Puts a vehicle there, on its wheels. Tells the player when there is no room, and leaves the one they are in. */
void bringVehicle(const ol::Vehicle &vehicle);

inline constexpr auto bringVehicleNeeds =
    ol::listOf<ol::rayNeeds, ol::natives::entitySetPosition, ol::Entity::velocityNeeds, ol::natives::entitySpin,
               ol::natives::vehicleOnGround>;
