#pragma once

#include "ol_loader/game.hpp"

namespace ol::loader {

enum class CodeResult : uint8_t {
    Works,
    Failed,      /* the log says where; everything is as before */
    NotTried,    /* nothing was done to the game */
    NotCleaned,  /* two small unused pages are left in the game */
    NotReleased, /* still attached, so the game stands still */
    NotRestored, /* the borrowed thread could not be put back, so the game must not go on */
};

/* Runs a routine of two instructions in new memory of the game, on one of its threads, and removes it again. */
CodeResult testCode(const Game &game);

} // namespace ol::loader
