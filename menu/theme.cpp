#include "ol/ol.hpp"

/* The color themes to choose from. The first one is the default. The settings keep the place in the list, so new ones
 * go to the end. */

namespace ol {

const char *const accentNames[] = {
    "Coral Bay", "Ocean",    "Crimson", "Lime",   "Amber", "Violet", "Flamingo", "Lagoon",
    "Graphite",  "Midnight", "Mint",    "Copper", "Rose",  "Sand",   nullptr,
};

const Accent accents[] = {
    {.left = 0xE8705A, .right = 0x3A1A3C},
    {.left = 0x1E5BFF, .right = 0x0A1A5E},
    {.left = 0xE8283C, .right = 0x5A0C14},
    {.left = 0x58C832, .right = 0x16480E},
    {.left = 0xF5A01E, .right = 0x5E360A},
    {.left = 0x8A48F0, .right = 0x2A125C},
    {.left = 0xFF5FA2, .right = 0x1FB5B0, .background = 0x140A12},
    {.left = 0x19C3C7, .right = 0x0B3A4A, .background = 0x061012},
    {.left = 0x9AA3AD, .right = 0x2A2E33},
    {.left = 0x4A63D8, .right = 0x0A0D24, .background = 0x05071A, .text = 0xDCE4FF},
    {.left = 0x7FE3B0, .right = 0x1C4A3A},
    {.left = 0xC9743A, .right = 0x3B1B10, .background = 0x120A06, .text = 0xFFEBDC},
    {.left = 0xFF8FB0, .right = 0x5A1F3A},
    {.left = 0xE3C78A, .right = 0x4A3A20, .text = 0xFFF6E0},
};

static_assert(count(accents) == count(accentNames) - 1, "every theme needs a name and its colors");

} // namespace ol
