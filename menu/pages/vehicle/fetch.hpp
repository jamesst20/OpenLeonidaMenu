#pragma once

#include "common/bring_vehicle.hpp"

#include "ol/ol.hpp"

/* Brings a vehicle that is too far away to be in the world: the player goes there, gets in and comes back in it. */
void fetchVehicle(const ol::Vec3 &place);

/* The closest vehicle at a place, or none while the place is far away. With `model` only one of that model. `reach` is
 * in metres. */
ol::Vehicle vehicleAt(const ol::Vec3 &place, const ol::VehicleModel *model = nullptr, float reach = 4.0F);

extern const ol::Feature fetchFeature;

inline constexpr auto fetchNeeds =
    ol::listOf<ol::Player::teleportNeeds, ol::Person::enterNeeds, ol::Vehicle::seatNeeds, ol::nearbyNeeds>;
