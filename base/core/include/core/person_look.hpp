#pragma once

#include "ol/entity.hpp"
#include "ol/memory.hpp"
#include "ol/outfit.hpp"

namespace ol::detail {

/* What the game keeps about the looks of a person. */
struct Look {
    uint8_t unknown[0x154];
    uint32_t outfitCount;
    uintptr_t outfits; /* pointers to WornOutfit */
    uint32_t count;
    uint32_t unknown2;
    uintptr_t groups[64]; /* of three pieces each */
};

static_assert(offsetof(Look, outfitCount) == 0x154, "what people wear must match the game");
static_assert(offsetof(Look, count) == 0x160, "what people wear must match the game");
static_assert(offsetof(Look, groups) == 0x168, "what people wear must match the game");

/* One that is loaded, whether somebody wears it or not. */
struct WornOutfit {
    uint8_t unknown1[0x178];
    uint64_t id;
    uint32_t variant;
    uint8_t unknown2[0x8];
    uint32_t pieceCount;
    uintptr_t pieces; /* see OutfitPiece */
};

struct OutfitPiece {
    uint32_t id;
    uint32_t style;
    uint8_t unknown[0x10];
};

static_assert(offsetof(WornOutfit, variant) == 0x180, "worn outfits must match the game");
static_assert(offsetof(WornOutfit, pieces) == 0x190, "worn outfits must match the game");
static_assert(sizeof(OutfitPiece) == 0x18, "worn outfits must match the game");

/* Where the look of somebody is, or 0. */
inline uintptr_t lookOf(const Entity &person) {
    auto *const find = addresses::personLook.function<uintptr_t(uint32_t)>();
    const uintptr_t object = person.object();
    return object && find ? find(memory::read<uint32_t>(object + values::entityId.get())) : 0;
}

} // namespace ol::detail
