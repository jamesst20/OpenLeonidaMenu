#pragma once

#include "ol/ol.hpp"

/* The memory of the game's scripts. What a script has in it moves to another place with every load, so it has to be
 * looked for. */
struct ScriptMemory {
    uintptr_t start = 0;
    uint64_t size = 0; /* 0 when it is not known */

    static ScriptMemory find();

    /* Whether something of this size can be there. An address from before a load may lead anywhere, so ask first. */
    [[nodiscard]] bool canHave(uintptr_t object, uint64_t itsSize) const;
};

/* The game's id for the class of something in there, the same in every version, or 0. */
uint64_t scriptClassOf(uintptr_t object);
