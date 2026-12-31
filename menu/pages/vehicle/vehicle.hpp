#pragma once

#include "common/arranged.hpp"
#include "vehicle/plate.hpp"

#include "ol/ol.hpp"

/* One metre per second, in km/h. */
inline constexpr float kmh = 3.6F;

extern const Rows quickFixRows;
extern const Rows getVehicleRows;
extern const Rows customizeRows;
extern const Rows plateRows;
extern const Rows maxOutRows;
extern const Rows cleanVehicleRows;

/* All vehicles, and what happens when one comes */
extern ol::Page spawnPage;
extern const ol::Page spawnOptionsPage;
extern const Rows deleteSpawnRows;
extern const ol::Feature spawnFeature;

/* Makes a vehicle in front of the player, some frames later. The parts are what it wears instead of what comes with its
 * look, and must stay where they are until then. Without a text for its plate, the game chooses one. Returns false
 * while the last one still loads. */
bool spawnVehicle(ol::VehicleModel model, const ol::VehicleVariant &look = {},
                  ol::List<const ol::VehiclePart> parts = {}, const plate::Text &plateText = {});

/* The same for one that the player picked: when they want to keep driving, it takes the place of theirs. `arrived`
 * gets it as soon as it is there. Returns false when it does not come, and tells the player why. */
bool getVehicle(ol::VehicleModel model, const ol::VehicleVariant &look = {}, ol::List<const ol::VehiclePart> parts = {},
                const plate::Text &plateText = {}, void (*arrived)(const ol::Vehicle &vehicle) = nullptr);

/* Whether it is one of the vehicles that the menu made. */
bool isMadeByMenu(const ol::Vehicle &vehicle);

/* A trailer: the player and their vehicle stay where they are. */
void spawnTrailer(ol::VehicleModel model);

/* Throws a new vehicle, metres per second. Only the last few stay. Does nothing while another one loads. */
void shootVehicle(ol::VehicleModel model, const ol::Vec3 &from, const ol::Vec3 &velocity);

/* Ready-made versions: every ready-made look of every vehicle */
extern const ol::Page looksPage;

/* Standout vehicles: the looks that the game has a name for */
extern ol::Page standoutsPage;

extern const Rows neonRows;
void showNeon(const ol::Page &page); /* for the `opened` of their page */
extern const Rows doorAndLightRows;
extern const ol::Feature controlsFeature;

extern const Rows speedRows;
extern const Rows stickToGroundRows;
extern const Rows boostRows;
extern const Rows speedometerRows;
extern const Rows crowdRows;
extern const ol::Feature drivingFeature;

extern const Rows lastCarRows;
extern const Rows carLookRows;
extern const Rows driftRows;
extern const Rows stuntRows;
extern const Rows seatRows;
extern const Rows drivingHelpRows;
extern const Rows carWeaponRows;
extern const Rows troubleRows;
extern const Rows breakVehicleRows;
extern const Rows carryRows;
extern const ol::Feature extrasFeature;

extern const Rows trailerRows;

/* Protection */
extern const ol::Page protectionPage;
extern const Rows stealRows;
extern const Rows vehicleGodRows;
extern const Rows carForcefieldRows;
extern const ol::Feature protectionFeature;
extern bool noVisualDamage;

/* Like Vehicle::repair, but one that is protected stays protected. */
void repairVehicle(const ol::Vehicle &vehicle);

/* 1 on its wheels, 0 on its side, -1 on its roof */
float roofUp(const ol::Vehicle &vehicle);

/* Rolls it back onto its wheels over the next frames. */
void putUpright(const ol::Vehicle &vehicle);

extern bool autoFlip;
extern const ol::Feature uprightFeature;
inline constexpr auto uprightNeeds = ol::listOf<ol::Entity::velocityNeeds, ol::natives::entitySpin>;
