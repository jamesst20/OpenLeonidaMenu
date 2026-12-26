#include "ol/ol.hpp"

/* The color themes to choose from. The first one is the default. */

namespace ol {

const char *const accentNames[] = {
    "Coral Bay", "Ocean", "Crimson", "Lime", "Amber", "Violet", nullptr,
};

const Accent accents[] = {
    {.left = 0xE8705A, .right = 0x3A1A3C}, {.left = 0x1E5BFF, .right = 0x0A1A5E}, {.left = 0xE8283C, .right = 0x5A0C14},
    {.left = 0x58C832, .right = 0x16480E}, {.left = 0xF5A01E, .right = 0x5E360A}, {.left = 0x8A48F0, .right = 0x2A125C},
};

static_assert(count(accents) == count(accentNames) - 1, "every theme needs a name and its colors");

} // namespace ol
