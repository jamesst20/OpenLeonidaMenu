#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows teleportRows;
extern const Rows autoTeleportRows;
extern const ol::Feature teleportFeature;

/* Where the player marked the map; it has no height. Returns false without a mark. */
bool findWaypoint(ol::Vec3 &out);

/* To what a mark on the map stands for. Marks without a height go to the ground there, and
 * a vehicle to where it has room. */
bool teleportToMark(const ol::Vec3 &position);

/* Map locations: everything that the game shows on the map, by kind */
extern ol::Page mapLocationsPage;
extern const ol::Feature mapLocationsFeature;

/* Teleport to vehicles */
extern const ol::Page toVehiclesPage;
extern const ol::Feature toVehiclesFeature;

/* Shows the name of each area when the player gets there */
extern bool showsAreaNames;
extern const ol::Feature areaNamesFeature;

inline constexpr auto areaNamesNeeds =
    ol::listOf<menu::addresses::personAreaPlace, menu::addresses::personAreas, menu::values::areaNames,
               menu::values::areaOnWater, ol::values::entityId, ol::addresses::textFiles>;

/* Movement & height */
extern const ol::Page heightPage;
extern const ol::Feature heightFeature;

/* Inside buildings: takes the player into a room */
extern ol::Page buildingsPage;
extern const ol::Feature buildingsFeature;

/* Hidden maps: places that are only there in some missions */
extern const ol::Page hiddenMapsPage;

/* My places: those that the player saved */
extern const ol::Page placesPage;
extern const ol::Feature placesFeature;
