#pragma once

#include "common/arranged.hpp"
#include "vehicle/plate.hpp"
#include "vehicle/vehicle_card.hpp"

#include "ol/ol.hpp"

/*
 * The player's own vehicles outside the garage of the game. The menu saves each one with everything it wears, and looks
 * after the vehicle itself while it is out there, so that what the player left in it stays. One of them can be the main
 * one, which a single row brings.
 */
extern const Rows keptVehicleRows; /* one for each, which leads to its page */
extern const Rows keepVehicleRows; /* keeps the one the player has now, and brings the main one */
extern const ol::Page garagePage;  /* to choose those of the convoy */
extern const ol::Feature garageFeature;

/* For the page with these rows: writes their names, and what stands beside the menu for a row. */
void openMyVehicles(const ol::Page &page);
VehicleCard myVehicleCard(const ol::Item &row);

/* Whether the menu looks after this one. The next vehicle that the player gets does not remove it. */
bool isSavedVehicle(const ol::Vehicle &vehicle);

/* What "Keep the vehicle I have now" does. */
void keepVehicleNow();

/* Those that are out there, for a list of places to go to. Returns how many. */
int32_t keptVehiclesOut(ol::List<ol::Vehicle> room);

inline constexpr auto keptVehicleNeeds =
    ol::listOf<ol::natives::entityKeep, menu::natives::markAddFor, menu::natives::markName, menu::natives::markRemove>;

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
