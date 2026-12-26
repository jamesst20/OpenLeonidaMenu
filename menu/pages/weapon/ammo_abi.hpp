#pragma once

#include "ol/types.hpp"
#include <stddef.h>

namespace menu::abi {

/* A gun in somebody's hands. */
struct HeldGun {
    struct Clip {
        uint8_t unknown1[0xc];
        int32_t rounds;
        uint8_t unknown2[4];
    };

    uint8_t unknown1[0x328];
    const Clip *clips;
    uint16_t clipCount;
    uint8_t unknown2[6];
    uint32_t currentClip;
    uint8_t unknown3[0xe54];
    int32_t clipSize;

    [[nodiscard]] int32_t missingRounds() const {
        const int32_t rounds = clips && currentClip < clipCount ? clips[currentClip].rounds : clipSize;
        return ol::clamp(clipSize - rounds, 0, clipSize);
    }
};

static_assert(sizeof(HeldGun::Clip) == 0x14, "the clips must match the game");
static_assert(offsetof(HeldGun, clips) == 0x328, "the gun must match the game");
static_assert(offsetof(HeldGun, currentClip) == 0x338, "the gun must match the game");
static_assert(offsetof(HeldGun, clipSize) == 0x1190, "the gun must match the game");

} // namespace menu::abi
