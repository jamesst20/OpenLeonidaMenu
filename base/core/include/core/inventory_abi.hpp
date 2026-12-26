#pragma once

#include "ol/weapon.hpp"
#include <stddef.h>

namespace ol::detail {

struct NewItem {
    uint8_t unknown1[0x60];
    uint32_t variant; /* or else the weapon */
    Weapon weapon;
    uint8_t unknown2[0x8];
    uint32_t reason;
    int32_t amount;
    uint32_t unknown3;
    uint8_t unknown4[0xc];
};

static_assert(offsetof(NewItem, weapon) == 0x64, "items must match the game");
static_assert(offsetof(NewItem, reason) == 0x70, "items must match the game");
static_assert(sizeof(NewItem) == 0x88, "items must match the game");

} // namespace ol::detail
