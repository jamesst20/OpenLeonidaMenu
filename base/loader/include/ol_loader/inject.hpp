#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "ol_loader/game.hpp"

/* The steps that put the core into the game, in order. Each logs what it did or what went wrong. */

namespace ol::loader {

/*
 * Allocates memory in the game near `hint`, which must be close enough to the game's code for a call.
 * A small stub in unused code space makes the game's own thread run mmap once, through the frame
 * hook; both are restored afterwards. Returns the address.
 */
std::optional<uint64_t> allocateInGame(const Game &game, uint64_t hint, size_t size);

/* Where the parts of the core are in the game. */
struct LoadedCore {
    static constexpr size_t trampolinesSize = 0x400;

    uint64_t trampolines; /* room for them */
    uint64_t codeHooks;   /* and for those of CodeHooks */
    uint64_t shared;      /* the SharedBlock */
    uint64_t tick;        /* the functions for the hooks */
    uint64_t pad;
    uint64_t render;
    uint64_t image;
    uint64_t sound;
};

/* Puts the core, its host table and the images in new memory inside the game. */
std::optional<LoadedCore> loadCore(const Game &game);

/* Points the game's frame, controller, render, image and sound calls at the core. If one fails, those
 * already in place are undone. */
bool installHooks(const Game &game, const LoadedCore &core);

} // namespace ol::loader
