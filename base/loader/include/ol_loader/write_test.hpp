#pragma once

#include "ol_loader/game.hpp"

namespace ol::loader {

enum class WriteResult : uint8_t {
    Works,
    NoEffect,    /* the bytes did not arrive; the memory is as before */
    NotTried,    /* no safe place for it */
    NotAttached, /* the system does not let this attach to the game */
    NotReleased, /* still attached, so the game stands still */
    NotRestored, /* the test bytes may still be there */
};

/* Writes a few bytes to unused memory at the end of the game's data, and takes them away again. */
WriteResult testWrite(const Game &game);

} // namespace ol::loader
