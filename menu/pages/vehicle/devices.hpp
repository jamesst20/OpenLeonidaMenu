#pragma once

#include "ol/ol.hpp"

/* What can be switched on any vehicle. */
namespace devices {

inline constexpr int32_t doors = 6;

void openDoors(const ol::Vehicle &vehicle);
void shutDoors(const ol::Vehicle &vehicle);
void lock(const ol::Vehicle &vehicle, bool on);

void lowerWindows(const ol::Vehicle &vehicle);
void raiseWindows(const ol::Vehicle &vehicle);
void smashWindows(const ol::Vehicle &vehicle);
void removeWindows(const ol::Vehicle &vehicle);

void burstTyres(const ol::Vehicle &vehicle);

/* Breaks what the game can take off it. */
void wreckBody(const ol::Vehicle &vehicle);

/* Does nothing while it already sounds. */
void setAlarm(const ol::Vehicle &vehicle, bool on);

/* The colours of the light below it, in the order of the names. The first one is "Off". */
extern const char *const neonNames[];
uint32_t neonColorOf(const ol::Item &choice);
void setNeon(const ol::Vehicle &vehicle, int32_t color);
int32_t neonOf(const ol::Vehicle &vehicle);

} // namespace devices
