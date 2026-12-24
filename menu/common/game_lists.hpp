#pragma once

#include "ol/ol.hpp"

/* The vehicles and weapons of the game as the groups of a catalog, in the order of VehicleKind and WeaponKind. The
 * names are in the player's language, so call these again each time a page opens. */
ol::List<const ol::CatalogGroup> vehicleGroups();
ol::List<const ol::CatalogGroup> weaponGroups();

/* What an entry of them stands for. */
constexpr ol::VehicleModel vehicleOf(const ol::CatalogEntry &entry) {
    return static_cast<ol::VehicleModel>(entry.id);
}

constexpr ol::Weapon weaponOf(const ol::CatalogEntry &entry) {
    return static_cast<ol::Weapon>(entry.id);
}
