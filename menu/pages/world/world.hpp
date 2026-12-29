#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* Ghost town, EMP mode and more */
extern const Rows densityRows;
extern const Rows blackoutRows;
extern const ol::Feature worldFeature;

extern const ol::Page weatherPage;
extern const ol::Feature weatherFeature;

extern const ol::Page waterPage;
extern const ol::Feature waterFeature;

extern const ol::Page timePage;
extern const ol::Feature timeFeature;

extern const Rows trafficDensityRows;
extern const Rows trafficRows;
extern const ol::Feature trafficFeature;

/* Sky & Physics */
extern const Rows gravityRows;
extern const Rows blackHoleRows;
extern const Rows skyRows;
extern const ol::Feature skyFeature;

extern const ol::Page clearPage;
extern const ol::Feature clearFeature;

/* Doors & safes */
extern const Rows masterKeyRows;
extern const Rows safeCodeRows;
extern const ol::Feature locksFeature;

/* Whether an object is one of the doors that can be locked. */
bool isDoor(uintptr_t object);

inline constexpr auto doorNeeds =
    ol::listOf<menu::addresses::objectMapName, menu::addresses::doorNumber, menu::addresses::doorFind>;

/* Deletes the street life around the player, over the next frames. */
void clearStreets();

/* Ped god mode */
extern const ol::Page pedGodPage;
extern const ol::Feature pedGodFeature;

/* Chaos */
extern const Rows lightningRows;
extern const Rows chaosRows;
extern const Rows bigBangRows;
extern const Rows zombieRows;
extern const ol::Feature chaosFeature;

/* Switches the engine of a vehicle off. */
void cutEngine(const ol::Entity &vehicle);
