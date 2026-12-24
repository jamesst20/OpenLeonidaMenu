#pragma once

#include "common/entity_data.hpp"

/* The start of what the game keeps about something in the water. */
struct Water {
    static constexpr uint8_t isFloating = 1;
    static constexpr uint8_t isIgnored = 0x40; /* the game treats it as if there were no water */

    uint8_t unknown1[0x10];
    uint8_t flags;
    uint8_t unknown2[0x33];
    float depth; /* the part of it that is under water, from 0 to 1 */
};

static_assert(offsetof(Water, depth) == 0x44, "it must match the game");

/* Where it is for an entity, or 0. */
inline uintptr_t waterOf(const ol::Entity &entity) {
    return dataOf(entity, menu::addresses::entityWater);
}

inline void setWaterFlag(uintptr_t water, uint8_t flag, bool on) {
    const uintptr_t place = water + offsetof(Water, flags);
    const uint32_t flags = ol::memory::read<uint8_t>(place);
    const uint32_t wanted = on ? flags | flag : flags & ~uint32_t{flag};
    if (water != 0 && wanted != flags) {
        ol::memory::write<uint8_t>(place, static_cast<uint8_t>(wanted));
    }
}
