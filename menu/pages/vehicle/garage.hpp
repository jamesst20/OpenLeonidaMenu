#pragma once

#include "common/arranged.hpp"
#include "vehicle/plate.hpp"

#include "ol/ol.hpp"

/* Vehicles that the player saved, with everything they wear. */
extern const Rows savedVehicleRows;
extern const ol::Page garagePage; /* to choose those of the convoy */
extern const ol::Feature garageFeature;

/* A saved vehicle, and what it wears. */
struct GarageVehicle {
    ol::VehicleModel model = ol::VehicleModel::None;
    ol::List<const ol::VehiclePart> parts; /* until the next one is asked for */
    plate::Text plateText;
};

/* One from the chosen bank: the chosen slot is the first in turn, and empty ones are left out. There is none in an
 * empty bank. */
GarageVehicle garageVehicle(int32_t turn);

/* What is in the chosen slot. */
void writeGarageSlot(ol::TextWriter &out);
