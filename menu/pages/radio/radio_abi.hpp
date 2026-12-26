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

/* One of the game's controls for how loud a kind of sound is. */
struct SoundControl {
    float unknown1[2];
    float volume;
    float volumeBefore;
    float target; /* it goes there over some time */
    float unknown2;
    float time;
    uint8_t unknown3[0x70];
    int16_t self;
    int16_t before; /* the next and the last one of the same kind */
    int16_t after;
    int16_t kind;
    uint8_t unknown4[8];
};

static_assert(offsetof(SoundControl, kind) == 0x92, "it must match the game");
static_assert(sizeof(SoundControl) == 0x9c, "it must match the game");

} // namespace menu::detail
