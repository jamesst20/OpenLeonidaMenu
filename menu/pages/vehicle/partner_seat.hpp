#pragma once

#include "ol/ol.hpp"

/* Jason or Lucia, whoever is not played, comes along in a new vehicle that the player is put in. */
namespace partnerSeat {

extern bool isOn;

/* The partner when they are with the player and can come along, or nobody. Ask before the player gets in. */
ol::Person whoComesAlong();

/* Puts them in the first free seat, the one beside the driver if possible. Tells the player when there is none. */
void seat(const ol::Person &partner, const ol::Vehicle &vehicle);

/* Whether the partner sits in it now, also while the switch is off. */
bool isIn(const ol::Vehicle &vehicle);

void forget();
void update();

/* Lets them take the wheel again. */
void release();

inline constexpr auto needed =
    ol::listOf<menu::natives::partnerPed, menu::natives::pedSeat, ol::Person::enterNeeds, ol::Vehicle::seatNeeds,
               ol::natives::pedVehicle, ol::natives::entityHealth, ol::natives::entityPosition>;

} // namespace partnerSeat
