#pragma once

#include "common/game_lists.hpp"

#include <string>

/* What a page calls the group of vehicles or weapons of this kind. */

inline std::string labelOf(const ol::CatalogGroup &group) {
    return std::string(group.name) + " (" + std::to_string(group.entries.size()) + ")";
}

inline const ol::CatalogGroup &groupOf(ol::VehicleKind kind) {
    return vehicleGroups()[static_cast<int32_t>(kind)];
}

inline const ol::CatalogGroup &groupOf(ol::WeaponKind kind) {
    return weaponGroups()[static_cast<int32_t>(kind)];
}
