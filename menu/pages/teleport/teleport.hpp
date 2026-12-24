#pragma once

#include "ol/ol.hpp"

extern const ol::Page teleportPage;
extern const ol::Feature teleportFeature;

/* Where the player marked the map; it has no height. Returns false without a mark. */
bool findWaypoint(ol::Vec3 &out);

/* To what a mark on the map stands for. Marks without a height go to the ground there. */
bool teleportToMark(const ol::Vec3 &position);

/* Map locations: everything that the game shows on the map, by kind */
extern ol::Page mapLocationsPage;
extern const ol::Feature mapLocationsFeature;

/* Teleport to vehicles */
extern const ol::Page toVehiclesPage;
extern const ol::Feature toVehiclesFeature;

/* Movement & height */
extern const ol::Page heightPage;
extern const ol::Feature heightFeature;

/* Hidden maps: places that are only there in some missions */
extern const ol::Page hiddenMapsPage;
extern const ol::Feature hiddenMapsFeature;

/* Saved locations */
extern const ol::Page placesPage;
extern const ol::Feature placesFeature;
