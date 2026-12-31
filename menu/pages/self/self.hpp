#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows healRows;
extern const ol::Feature selfFeature;

/* Whether nothing can hurt the player, by god mode or as Hulk. */
bool isPlayerProtected();

/* Health & body */
extern const Rows healthRows;
extern const Rows cleanBodyRows;
extern const Rows suicideRows;
extern const ol::Feature bodyFeature;

/* Takes away blood, marks, dirt and water. */
void cleanPlayer();

/* Consumables Menu */
extern ol::Page consumablesPage;
extern const ol::Feature consumablesFeature;
extern const ol::List<const ol::CatalogEntry> foodItems;
extern const ol::List<const ol::CatalogEntry> drinkItems;

/* Movement */
extern const Rows runJumpRows;
extern const Rows glideRows;
extern const Rows noClipRows;
extern const ol::Feature movementFeature;
extern bool noRagdoll;

/* They stay on their feet for a moment, such as when they knock somebody over, and land well from any height. */
void bracePlayer();
inline constexpr auto braceNeeds =
    ol::listOf<menu::natives::pedCanRagdoll, ol::natives::pedDamageScale, ol::addresses::entityObject,
               menu::addresses::pedEvents, menu::addresses::landingOf, menu::addresses::pedMovement>;

bool isInAir(const ol::Player &player);

/* Call it in every frame in which the player should not tumble when they come down, from any height. */
void landOnFeet();
inline constexpr auto landNeeds =
    ol::listOf<braceNeeds, menu::natives::pedJumping, menu::natives::pedIsDown, ol::natives::entityHeight,
               ol::natives::pedVehicle, ol::Entity::velocityNeeds, ol::rayNeeds>;

extern bool jetpack;  /* shown there too */
extern bool superman; /* flying without a vehicle; shown on the Abilities page */

/* Whether the jetpack carries the player: from R1 until they are back on the ground. */
bool isJetpackFlying(const ol::Player &player);
extern const ol::Feature jetpackFeature;

/* Where the left stick points, seen from the camera. */
ol::Vec3 stickDirection();

/* Abilities */
extern const Rows seatbeltRows;
extern const Rows swimFallRows;
extern const Rows flyRows;
extern const Rows powerRows;
extern const Rows explodeMyselfRows;
extern const ol::Feature abilitiesFeature;
extern bool hulk; /* god mode, super jump and super punch at once */

/* Blocking in fist fights */
extern const Rows blockRows;
extern const ol::Feature blockFeature;

/* Walk on water / air, flight */
extern const Rows walkOnWaterRows;
extern const Rows floatingCarRows;
extern const ol::Feature flightFeature;

/* Body, look, sound */
extern const Rows painSoundRows;
extern const Rows walkStyleRows;
extern const Rows thinBodyRows;
extern const Rows flashInvisibleRows;
extern const ol::Feature lookFeature;

/* Forcefield */
extern const Rows forcefieldRows;
extern const ol::Feature forcefieldFeature;

/* Stealth & invisibility */
extern const Rows invisibleRows;
extern const Rows stepNoiseRows;
extern const ol::Feature stealthFeature;

/* Possess and clone */
extern const Rows cloneMyselfRows;
extern const Rows possessRows;
extern const ol::Feature possessFeature;

/* Clones made with "Somebody like me". Returns false when there are none. */
bool deleteCloneOfMyself();
bool isInAnotherBody(); /* while their own stands around, or is gone */
ol::Person ownBody();   /* also while they are in another one; empty when it is gone */

/* Why the player should not change bodies now, or nullptr. */
const char *reasonToStay();

/* From another body, also when there is a reason to stay. Returns false when they are still in it, and tells why. */
bool returnToOwnBody();

/* While the player is somebody else and the game made their own body anew. */
void replaceOwnBody(const ol::Person &person);

/* Makes a whole person or animal and gives the player that body. Their own body stays where it is, as when they possess
 * somebody. Calls `before` right before the player changes over. Returns false when it does not begin, and tells why.
 */
bool playAsWhole(uint64_t model, void (*before)() = nullptr);
bool isPlayingAsWhole(); /* one of those */
bool isBodyLoading();    /* until the player is in it */
bool cancelBody();       /* returns false when none was loading */
inline constexpr const ol::OffsetId *playAsWholeNeeds =
    ol::needs<menu::natives::playerBecome, ol::natives::entityKeep, ol::natives::entityHealth, ol::personNeeds,
              ol::Entity::removeNeeds, ol::Entity::moveNeeds>;
