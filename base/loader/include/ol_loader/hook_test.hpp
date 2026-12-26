#pragma once

#include "ol_loader/game.hpp"

namespace ol::loader {

enum class HookResult : uint8_t {
    Works,
    Failed,      /* the log says where; everything is as before */
    NotTried,    /* nothing was done to the game */
    NotCalled,   /* the slot was changed, but the game did not use it */
    NoAnswer,    /* the game did not say who the player is */
    Stuck,       /* the routine or the game stopped going on; the slot is put back */
    LeftOver,    /* it worked and the slot is put back, but the memory of the routine stays */
    NotUnhooked, /* the routine is still in use, which does no harm by itself */
    NotReleased, /* still attached, so the game stands still */
    NotRestored, /* the borrowed thread could not be put back, so the game must not go on */
};

/* For some seconds, each time the game reads the controller, a routine of ours asks it who the player is. */
HookResult testHook(const Game &game);

} // namespace ol::loader
