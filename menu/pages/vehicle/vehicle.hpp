#pragma once

#include "ol/ol.hpp"

/* One metre per second, in km/h. */
inline constexpr float kmh = 3.6F;

extern const ol::Page vehiclePage;

/* Spawn Vehicle and Spawn Options Menu */
extern ol::Page spawnPage;
extern const ol::Page spawnOptionsPage;
extern const ol::Feature spawnFeature;

/* Makes a vehicle in front of the player, some frames later. The parts are what it wears instead of what comes with its
 * look, and must stay where they are until then. */
void spawnVehicle(ol::VehicleModel model, const ol::VehicleVariant &look = {},
                  ol::List<const ol::VehiclePart> parts = {});

/* A trailer: the player and their vehicle stay where they are. */
void spawnTrailer(ol::VehicleModel model);

/* Throws a new vehicle, metres per second. Only the last few stay. Does nothing while another one loads. */
void shootVehicle(ol::VehicleModel model, const ol::Vec3 &from, const ol::Vec3 &velocity);

/* Game Ready Vehicles: every ready-made look of every vehicle */
extern const ol::Page looksPage;

extern const ol::Page controlsPage;
extern const ol::Feature controlsFeature;
void openDoors(const ol::Vehicle &vehicle);

extern const ol::Page drivingPage;
extern const ol::Feature drivingFeature;

extern const ol::Page extrasPage;
extern const ol::Feature extrasFeature;

extern const ol::Page towingPage;
extern const ol::Feature towingFeature;

/* Protection */
extern const ol::Page protectionPage;
extern const ol::Feature protectionFeature;

/* Like Vehicle::repair, but one that is protected stays protected. */
void repairVehicle(const ol::Vehicle &vehicle);

/* 1 on its wheels, 0 on its side, -1 on its roof */
float roofUp(const ol::Vehicle &vehicle);

/* Rolls it back onto its wheels over the next frames. */
void putUpright(const ol::Vehicle &vehicle);

extern bool autoFlip;
extern const ol::Feature uprightFeature;
inline constexpr auto uprightNeeds = ol::listOf<ol::Entity::velocityNeeds, ol::natives::entitySpin>;
