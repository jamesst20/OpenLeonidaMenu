#pragma once

#include <cstdint>

#include "ol_loader/game.hpp"

/* Puts the core into the game. */

namespace ol::loader {

enum class LoadResult : uint8_t {
    Loaded,
    NotTried,    /* the log says why; nothing was changed */
    Failed,      /* the log says where; everything is as before */
    LeftOver,    /* some of it is still in the game */
    NotReleased, /* still attached, so the game stands still */
    NotRestored, /* the borrowed thread could not be put back, so the game must not go on */
};

struct LoadedMenu {
    LoadResult result = LoadResult::NotTried;
    uint64_t shared = 0; /* the SharedBlock */
};

/* While the game stands still for a moment: maps memory, copies the core with its host table and images, makes only its
 * code executable, and points the game's controller, render and image slots at it. The game's own code is not changed.
 * If a step fails, all are undone. */
LoadedMenu loadMenu(const Game &game);

} // namespace ol::loader
