#pragma once

#include "core/shared.hpp"
#include "ol/input.hpp"
#include "ol/native.hpp"
#include "ol/types.hpp"

/*
 * What the loader hands to the core, and the functions its hooks call. The loader fills the table
 * for the running game, so the core never depends on a game version or on where the game is mapped.
 */

namespace ol {

/* Stands for an entry the running game version does not have. */
inline constexpr uint64_t unknownOffset = UINT64_MAX;

struct Picture {
    static constexpr uint64_t colors = 256;

    enum class Format : int32_t {
        Palette, /* the data starts with 256 RGB colours, and then has the number of its colour for each pixel */
        Rgb,     /* three bytes for each pixel */
        Rgba,    /* four, and the last one is 0 where it is see-through */
    };

    const uint8_t *data;
    int32_t width;
    int32_t height;
    Format format;
};

/* The picture at the top of the menu, in the built-in theme with this name. */
struct HeaderPicture {
    char name[64];
    Picture picture;
};

struct Host {
    static constexpr int32_t mostHeaders = 16;

    uint64_t offsets[offsetCount]; /* live addresses and plain values, by OffsetId::index */
    uint64_t imageBase;

    uint64_t (*clock)(); /* microseconds; may be nullptr */

    HeaderPicture headers[mostHeaders]; /* the unused ones have no name */

    const char *gameVersion;
    const char *gameTitle;

    const char *settings; /* the saved text, or nullptr */
    size_t settingsLength;

    SharedBlock *shared;
};

/* The table given to startCore, or nullptr before it. */
const Host *host();

void startCore(const Host *host);

/* Forgets the last help text. */
void resetHelp();

/* The loader finds these by name. */
extern "C" {

/* After each script of the game. Does its work once per game frame. */
void ol_core_tick();

/* What the game gets to see of the controller. The trampoline writes the sticks over those it read. */
struct PadAnswer {
    uint32_t hidden; /* buttons */
    uint8_t leftX;   /* centered at 128, like the others */
    uint8_t leftY;
    uint8_t rightX;
    uint8_t rightY;
};
static_assert(sizeof(PadAnswer) == sizeof(uint64_t), "it must fit into one register");

/* From the controller hook, before the one below, with what the game just read. Adds the external controller to it. */
void ol_core_external_pad(GamePad *read, int32_t controllerId);

/* From the controller hook, possibly on another thread, for each controller. Sticks are signed and centered at 0. */
PadAnswer ol_core_pad(uint32_t held, int8_t leftX, int8_t leftY, int8_t rightX, int8_t rightY, int32_t controllerId);

/* From the render thread's Acquire hook, with the render holder. */
void ol_core_render(void *holder);

/* From the ImageCreator hook. Returns a GFx image for one of the menu's own URLs, or nullptr to let
 * the game handle it. */
void *ol_core_image(void *creator, void *args, void *url);

/* From the hook on every playing sound of the game, on its audio threads. `hasSamples` is what the game's own routine
 * returned. */
void ol_core_sound(void *sound, bool hasSamples);

/* The loader writes the address of the host table here once everything is in place, and the first hook that runs
 * starts the core. */
extern const Host *ol_boot_host;
}

} // namespace ol
