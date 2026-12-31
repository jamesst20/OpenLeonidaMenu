#pragma once

#include "ol/ol.hpp"

/* Trackers and locks, on the Protection page */
extern const ol::Feature theftFeature;
extern bool noTracker;
extern bool opensLocked;

/* Needs Vehicle::partNeeds. */
bool hasTracker(const ol::Vehicle &vehicle);

/* Without its tracker the police cannot find a stolen vehicle. */
void removeNearbyTrackers();

inline constexpr auto openNeeds =
    ol::listOf<ol::nearbyNeeds, ol::natives::pedVehicle, ol::addresses::vehicleRiders, menu::addresses::entityPrompts,
               menu::addresses::vehicleSeal, menu::natives::vehicleLock, menu::natives::vehicleAllowEntry,
               menu::natives::entityAllowPrompt, menu::natives::vehicleSetSeal>;
