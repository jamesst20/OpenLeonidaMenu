#pragma once

#include <cstdint>

#include "ol_loader/game.hpp"

/* Puts the core into the game. */

namespace ol::loader {

enum class LoadResult : uint8_t {
    Loaded,
    NotTried,    /* the log says why; nothing was changed */
    Failed,      /* the log says where; everything is as before */
    LeftOver, /* some of it is still in the game */
};

struct LoadedMenu {
    LoadResult result = LoadResult::NotTried;
    uint64_t shared = 0; /* the SharedBlock */
};

/* While the game runs, and without attaching to it: lets the game's own thread ask for memory, copies the core there with
 * its host table and images, makes only its code executable, and points the game's controller, render and image slots at
 * it. The game's own code is not changed. If a step fails, the slots are as before; the new memory may stay. */
LoadedMenu loadMenu(const Game &game);

} // namespace ol::loader
