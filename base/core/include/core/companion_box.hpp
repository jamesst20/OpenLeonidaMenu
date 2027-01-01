#pragma once

#include "ol/types.hpp"

namespace ol {

/* What the core and the companion of the menu tell each other, which the loader passes on: see ol/companion.hpp. Each
 * field is written by one side only, and the number of a message comes last. */
struct CompanionBox {
    static constexpr uint32_t mostToIt = 0x2000 - 1;
    static constexpr uint32_t mostFromIt = 0xA000;

    enum class Wish : uint32_t { Unsaid, No, Yes };
    enum class State : uint32_t { Off, Starting, Connected, Failed };

    /* --- By the core --- */
    Wish wish;
    struct {
        uint32_t kind;
        uint32_t size;
        char text[mostToIt];
        uint32_t number; /* of the message, from 1 on */
    } toIt;
    uint32_t shown; /* the number of the last message from it that a feature got */
    uint32_t read;  /* and of the last one that is no longer needed */

    /* --- By the loader --- */
    uint32_t isThere; /* the menu has one */
    State state;
    uint32_t passedOn; /* the number of the last message to it */
    struct {
        uint32_t kind;
        uint32_t size;
        char text[mostFromIt + 1]; /* with a zero at its end */
        uint32_t number;
    } fromIt;
};

} // namespace ol
