#pragma once

#include "ol/native.hpp"
#include "ol/weapon.hpp"

/* Special weapons, such as the gun of a character or one that is found somewhere: a weapon with a look and parts that
 * always stay the same. */

namespace ol {

struct WeaponVariant {
    uint32_t id = 0; /* 0 for none */
    Weapon weapon = Weapon::None;
    uint32_t item = 0; /* what makes it look like that */

    explicit constexpr operator bool() const { return id != 0; }
};

/* Enough room for all of them. */
inline constexpr int32_t mostWeaponVariants = 200;

/* All that the game has. Writes to `room`, and returns what was used of it. This reads a long table, so do it when a
 * page opens and not in every frame. */
List<const WeaponVariant> weaponVariants(List<WeaponVariant> room);

/* In the player's language, or nullptr: a few have no name. Do not keep it, like any gameText. */
const char *nameOf(const WeaponVariant &variant);

inline constexpr auto weaponVariantNeeds =
    listOf<addresses::weaponVariants, addresses::assetMemory, addresses::itemCatalog>;

} // namespace ol
