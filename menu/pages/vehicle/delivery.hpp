#pragma once

#include "vehicle/owned.hpp"

#include "ol/ol.hpp"

/* The phone brings a vehicle of the player for free some times a day. */
extern const ol::List<const ol::Item> deliveryRows;

/* Looks for the script that delivers, which takes a few seconds, to know later whether it is busy. */
void prepareDelivery();

/* Orders a vehicle of the player, as the phone does. Tells the player when that is not possible now. */
void orderDelivery(const OwnedVehicle &vehicle, ol::VehicleModel model);

inline constexpr auto deliveryNeeds = ol::listOf<menu::addresses::scriptEvent, menu::addresses::scriptMemory>;

extern const ol::Feature deliveryFeature;
