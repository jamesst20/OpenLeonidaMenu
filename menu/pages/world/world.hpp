#pragma once

#include "ol/ol.hpp"

/* World Menu, with ghost town and EMP mode */
extern const ol::Page worldPage;
extern const ol::Feature worldFeature;

extern const ol::Page weatherPage;
extern const ol::Feature weatherFeature;

extern const ol::Page waterPage;
extern const ol::Feature waterFeature;

extern const ol::Page timePage;
extern const ol::Feature timeFeature;

extern const ol::Page trafficPage;
extern const ol::Feature trafficFeature;

/* Sky & Physics */
extern const ol::Page skyPage;
extern const ol::Feature skyFeature;

extern const ol::Page clearPage;
extern const ol::Feature clearFeature;

/* Doors & safes */
extern const ol::Page locksPage;
extern const ol::Feature locksFeature;

/* Whether an object is one of the doors that can be locked. */
bool isDoor(const ol::Entity &object);

inline constexpr auto doorNeeds =
    ol::listOf<menu::addresses::objectMapName, menu::addresses::doorNumber, menu::addresses::doorFind>;

/* Deletes the street life around the player, over the next frames. */
void clearStreets();

/* Ped god mode */
extern const ol::Page pedGodPage;
extern const ol::Feature pedGodFeature;

/* Chaos */
extern const ol::Page chaosPage;
extern const ol::Feature chaosFeature;

/* Switches the engine of a vehicle off. */
void cutEngine(const ol::Entity &vehicle);
