#pragma once

#include "ol/types.hpp"

namespace ol {

/* Two channels at 48 kHz, as the game plays its own sounds. */
struct SoundFrame {
    int16_t left;
    int16_t right;
};

/*
 * How the core asks the loader for songs, and gets their sound. Only the loader can read files, so it turns them into
 * sound a moment ahead. Each field is written by one side only.
 */
struct MusicBox {
    static constexpr uint32_t rate = 48000;
    static constexpr int32_t mostSongs = 160;
    static constexpr int32_t nameSize = 64;
    static constexpr uint32_t ringSize = 8192; /* a power of two, about 170 ms */

    enum class SongState : uint32_t { Playing, Ended, Failed };

    /* What the core wants and how far it is. The loader reads all of it at once. */
    struct Wanted {
        uint32_t song;       /* the place of a song + 1, or 0 for silence, and above it a number that changes */
        uint32_t list;       /* changes when the folder should be read again */
        uint32_t framesRead; /* goes on rising, also with the next song */
    };

    /* What the loader did about it. The song is the one that was asked for, so an old answer can be told from a new. */
    struct Answer {
        uint32_t songStart; /* the count of frames at which it began */
        uint32_t songSeconds;
        SongState state;
        uint32_t song;
    };

    Wanted wanted;
    Answer answer;
    uint32_t framesWritten;
    uint32_t songCount;
    uint32_t list; /* the last reading of the folder that is done */
    char names[mostSongs][nameSize];
    SoundFrame ring[ringSize];
};

} // namespace ol
