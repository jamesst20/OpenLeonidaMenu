#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows ammoRows;
extern const Rows crosshairRows;
extern const ol::Feature weaponFeature;

bool isPlayerShooting();

/* A place in front of the player for bullets to start. */
ol::Vec3 muzzle();

/* Fills up the ammo of a weapon the player has. */
void fillAmmo(ol::Weapon weapon);

/* The clip of the gun in the player's hands, and as much ammo as the game allows besides. */
void fillHeldGun();

/* Without taking the rounds from the rest of the ammo. */
void refillClip();

inline constexpr auto ammoNeeds =
    ol::listOf<ol::natives::pedCurrentWeapon, ol::addresses::inventoryAmount, ol::addresses::inventoryOf,
               ol::addresses::entityObject, menu::natives::pedAmmoType, menu::natives::pedMaxAmmo,
               menu::natives::pedSetAmmo, menu::natives::pedRefillClip, menu::addresses::heldGun>;

/* Give weapon */
extern ol::Page givePage;
extern const ol::Feature giveFeature;

/* Gives the player these weapons, one after the other. */
void giveWeapons(ol::List<const ol::Weapon> weapons);

/* Only those that the player does not have on them. The last one ends up in the hands. When there is no room, another
 * weapon goes, but none of these. */
void giveMissingWeapons(ol::List<const ol::Weapon> weapons);

/* Puts an ordinary one of the same weapon away first. The ones to keep never make room for it. */
void giveWeapon(const ol::WeaponVariant &variant, ol::List<const ol::Weapon> keep = {});

/* Whether one of these is still on its way. */
bool isGivingWeapons();

/* Special weapons */
extern ol::Page variantsPage;

/* Weapon Editor */
extern ol::Page editorPage;
extern const ol::Feature editorFeature;

/* A gun that the editor changes. */
struct OwnedGun {
    ol::Person owner;
    ol::Weapon weapon = ol::Weapon::None;
};

/* Writes the guns to change, and returns how many there are. */
using GunSource = int32_t (*)(ol::List<OwnedGun> room);

/* Makes a page a Weapon Editor for the first of these guns. The same guns of the others change along with it. Call it
 * when the page opens. */
void editGuns(ol::Page &page, GunSource source);

extern const ol::Page inventoryPage;
extern const Rows parachuteRows;
extern const ol::Feature inventoryFeature;
extern bool carryAllGuns;

extern const Rows bulletRows;
extern const Rows quietExplosionRows;
extern const ol::Feature bulletsFeature;

extern const ol::Page aimbotPage;
extern const Rows steadyAimRows;
extern const ol::Feature aimbotFeature;

/* Points at the nearest target once, when the player starts to aim. */
extern bool aimSnap;

/* What needs to find a target. */
inline constexpr auto targetNeeds = ol::listOf<ol::nearbyNeeds, ol::cameraRayNeeds, ol::natives::entityHealth,
                                               menu::natives::pedGroup, ol::natives::pedVehicle>;
inline constexpr auto aimbotNeeds = ol::listOf<targetNeeds, menu::natives::cameraAim>;

extern const Rows aimModeRows;
extern const Rows invisibleWeaponRows;
extern const Rows moreBulletRows;
extern const Rows impactRows;
extern const Rows gunModeRows;
extern const ol::Feature gunModesFeature;

/* What needs to know where a shot ends. */
inline constexpr auto shotNeeds = ol::listOf<ol::cameraRayNeeds, menu::natives::pedShooting>;

/* Fun guns, with Shoot vehicles, Shoot peds and the punches */
extern const Rows noLimitRows;
extern const Rows shootThingsRows;
extern const Rows gravityGunRows;
extern const Rows punchRows;
extern const ol::Feature funGunsFeature;

extern const ol::Feature shootFeature;
extern bool shootVehicles;
extern int32_t shootPeople;
extern const char *const shootPeopleNames[];

extern const ol::Feature punchFeature;
extern const ol::IntRange punchRange;
extern bool superPunch;
extern bool explosivePunch;
extern bool deadlyPunch;
extern int32_t punchPower;
