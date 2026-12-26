#pragma once

#include "ol/ol.hpp"

extern const ol::Page vehiclePage;
extern const ol::Feature vehicleFeature;

/* Adds a page with the parts that fit the vehicle the player is in. */
extern ol::Page partsPage;

/* Makes a vehicle in front of the player, some frames later. The parts are what it wears instead of its usual ones, and
 * must stay where they are until then. */
void spawnVehicle(ol::VehicleModel model, ol::List<const ol::VehiclePart> parts = {});
