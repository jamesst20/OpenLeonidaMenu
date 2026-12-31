#pragma once

#include "common/fixed_list.hpp"

/* The room that a weapon takes. The player can carry only a few of the last three. */
enum class Room : uint8_t { None, Thrown, Melee, SmallGun, LargeGun };

Room roomOf(ol::Weapon weapon);
bool isGun(ol::Weapon weapon);

/* A weapon that somebody has on them. */
struct CarriedWeapon {
    ol::Person owner;
    uintptr_t item = 0;
    ol::Weapon weapon = ol::Weapon::None;
    bool isOwned = false; /* or else it was only picked up */

    /* Puts it in the storage, or deletes it when it is not owned. */
    [[nodiscard]] bool putAway() const;
};

using CarriedWeapons = FixedList<CarriedWeapon, 64>;

/* Without tools such as binoculars. */
CarriedWeapons carriedWeapons(const ol::Person &owner = ol::Player::current());

/* The special weapon that a carried one is, of those that the game has, or an empty one. What makes a weapon special
 * is an item inside it. */
ol::WeaponVariant variantOf(const CarriedWeapon &carried, ol::List<const ol::WeaponVariant> variants);

/* To give the same ones back later with giveMissingWeapons. The one in the hands is the last. */
using Loadout = FixedList<ol::Weapon, 64>;
Loadout playerLoadout();

inline constexpr auto carriedNeeds =
    ol::listOf<ol::addresses::inventoryOf, menu::addresses::weaponItem, ol::addresses::entityObject>;
