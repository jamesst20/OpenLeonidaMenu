#pragma once

#include <stddef.h>
#include <stdint.h>

namespace menu::detail {

/* What the game wants to know about a song to play. */
struct SongRequest {
    uint32_t kind = 0xaaaaaa12;
    uint32_t unknown1 = 0xaa;
    uint32_t track = 0;
    uint32_t otherTrack = 0xffffffff;
    uint32_t list = 0;
    float start = 0.0F;
    uint32_t unknown2[10] = {};
};

static_assert(offsetof(SongRequest, list) == 0x10, "it must match the game");
static_assert(sizeof(SongRequest) == 0x40, "it must match the game");

} // namespace menu::detail
