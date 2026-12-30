#pragma once

#include "common/arranged.hpp"
#include "common/fight.hpp"

#include "ol/ol.hpp"

extern const Rows followerRows;
extern const Rows spawnGuardRows;
extern const Rows guardBehaviourRows;
extern const Rows reviveRows;
extern const Rows guardWeaponRows;
extern const Rows removeGuardRows;
extern const Rows guardsInMyCarRows;
extern const ol::Feature bodyguardFeature;

/* The weapon chosen for them, or none. */
ol::Weapon guardWeapon();

void eachGuard(void (*visit)(const ol::Person &guard));
int32_t guardCount();

/* Gets new ones until there are that many. Returns how many are missing. */
int32_t bringGuards(int32_t total);
inline constexpr auto newGuardNeeds =
    ol::listOf<ol::personNeeds, fightNeeds, ol::Person::followNeeds, ol::natives::pedAccuracy>;

/* Makes somebody a bodyguard, like the ones that the menu makes. */
void addGuard(const ol::Person &person);

/* Puts any of the everyday clothes of its model on one of them. */
void dressRandomly(const ol::Person &guard);

/* Makes them follow the player again, when they should. */
void callGuard(const ol::Person &guard);

bool areGuardsFighting();

/* Who should be attacked, or nobody: the one the player aims at, or else the nearest enemy. */
ol::Person findTarget();

extern const Rows spawnedPedRows;
extern const Rows petRows;
extern const Rows enemyRows;
extern const ol::Feature otherPedsFeature;

/* One of the people chosen as attackers, but never a dog. */
uint64_t attackerModel();

/* Makes them an enemy with a weapon, who still needs an order to attack. */
void addAttacker(const ol::Person &person);

/* Companions: clones of the player, and passengers */
extern const Rows cloneOfMeRows;
extern const Rows deleteCloneRows;
extern const Rows passengerRows;
extern const ol::Feature companionsFeature;

/* Gives somebody the body and the clothes of the player, once they have loaded. */
void dressLikePlayer(const ol::Person &person);

extern const Rows walkToWaypointRows;
extern const ol::Feature playerActionsFeature;

/* Convoy: guards who follow in their own cars */
extern const Rows convoyRows;
extern const ol::Feature convoyFeature;
bool isInConvoy(const ol::Person &guard);
bool isDrivingInConvoy(const ol::Person &guard);
void renewConvoy(); /* after the player chose what they drive */

/* Chauffeur: somebody who drives the player */
extern const Rows chauffeurRows;
extern const ol::Feature chauffeurFeature;

/* Clothes and guns: how the guards look */
extern const Rows guardLookRows;
void listOutfits(const ol::Page &page); /* for the `opened` of their page */
void eachChosenGuard(void (*visit)(const ol::Person &guard));
void showNoChosenGuard();
extern const ol::Feature guardLooksFeature;
