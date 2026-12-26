#pragma once

#include "ol/types.hpp"
#include <stddef.h>

namespace menu::abi {

/* What the game wants to know to move the water, as boats and explosions do. It takes the whole request. */
struct alignas(16) WaterPush {
    enum class Kind : uint32_t { Lift = 7 };

    Kind kind = Kind::Lift;
    uint8_t unknown1[0x3c] = {};
    float position[4] = {};
    float spread = 0.0F; /* metres; it reaches about twice as far */
    uint8_t unknown2[0x8] = {};
    float strength = 0.0F; /* less than 0 pushes it down */
    uint8_t unknown3[0x40] = {};
};

static_assert(offsetof(WaterPush, position) == 0x40, "a request must match the game");
static_assert(offsetof(WaterPush, spread) == 0x50, "a request must match the game");
static_assert(offsetof(WaterPush, strength) == 0x5c, "a request must match the game");
static_assert(sizeof(WaterPush) == 0xa0, "a request must match the game");

} // namespace menu::abi
