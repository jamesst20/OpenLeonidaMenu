#pragma once

#include "ol_loader/game.hpp"

namespace ol::loader {

enum class SlotResult : uint8_t {
    Works,
    Unproven,    /* the write was accepted, but there was no empty place to see that it arrives */
    Refused,     /* nothing was changed */
    NoEffect,    /* accepted, but the bytes did not arrive */
    NotTried,    /* the memory is not as expected; nothing was done */
    NotAttached, /* the system does not let this attach to the game */
    NotReleased, /* still attached, so the game stands still */
    NotRestored, /* the page is not as it was */
};

/* Writes the value of the render slot over itself, and a few bytes to an empty place on its page, which are taken away
 * before the game goes on. */
SlotResult testSlot(const Game &game);

} // namespace ol::loader
