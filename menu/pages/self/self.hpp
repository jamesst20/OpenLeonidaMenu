#pragma once

#include "ol/ol.hpp"

extern const ol::Page selfPage;
extern const ol::Feature selfFeature;

/* Whether nothing can hurt the player, by god mode or as Hulk. */
bool isPlayerProtected();

/* Health & body */
extern const ol::Page bodyPage;
extern const ol::Feature bodyFeature;

/* Takes away blood, marks, dirt and water. */
void cleanPlayer();

/* Consumables Menu */
extern ol::Page consumablesPage;
extern const ol::Feature consumablesFeature;
extern const ol::List<const ol::CatalogEntry> foodItems;
extern const ol::List<const ol::CatalogEntry> drinkItems;

/* Movement */
extern const ol::Page movementPage;
extern const ol::Feature movementFeature;
extern bool noRagdoll;
void bracePlayer();   /* they stay on their feet for a moment, such as when they knock somebody over */
extern bool jetpack;  /* shown there too */
extern bool superman; /* flying without a vehicle; shown on the Abilities page */

/* Whether the jetpack carries the player: from R1 until they are back on the ground. */
bool isJetpackFlying(const ol::Player &player);
extern const ol::Feature jetpackFeature;

/* Where the left stick points, seen from the camera. */
ol::Vec3 stickDirection();

/* Abilities */
extern const ol::Page abilitiesPage;
extern const ol::Feature abilitiesFeature;
extern bool hulk; /* god mode, super jump and super punch at once */

/* Walk on water / air, flight */
extern const ol::Page flightPage;
extern const ol::Feature flightFeature;

/* Body, look, sound */
extern const ol::Page lookPage;
extern const ol::Feature lookFeature;

/* Forcefield */
extern const ol::Page forcefieldPage;
extern const ol::Feature forcefieldFeature;

/* Stealth & invisibility */
extern const ol::Page stealthPage;
extern const ol::Feature stealthFeature;

/* Possess and clone */
extern const ol::Page possessPage;
extern const ol::Feature possessFeature;
bool isInAnotherBody(); /* while their own stands around */

/* Makes an animal and gives the player its body. Their own body stays where it is, as when they possess somebody. */
void playAsAnimal(uint64_t model);
bool isPlayingAsAnimal(); /* one of those */
void endPlayingAsAnimal();
extern const ol::OffsetId *const playAsAnimalNeeds;
