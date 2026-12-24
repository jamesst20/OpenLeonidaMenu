#pragma once

#include "ol/types.hpp"

/* The look of the menu and the buttons that open it. Pages may change `config` directly: the menu
 * follows it every frame, and it is saved with the other settings. */

namespace ol {

/* The side of the screen the menu is on, in the order of anchorNames. */
enum class Anchor : int32_t { Right, Centre, Left };

/* Sizes are on a stage of 3840 by 2160, at a scale of 100%. */
struct Theme {
    int32_t scale; /* percent */
    int32_t width;
    int32_t rows; /* most rows shown at once */
    int32_t header;
    int32_t row;
    int32_t radius;
    int32_t anchor; /* index into anchorNames */
    int32_t offsetX;
    int32_t offsetY;
    int32_t accent; /* index into accents */
};

struct Config {
    int32_t openLeft;  /* index into openLeftNames */
    int32_t openRight; /* index into openRightNames */
    bool search;       /* on the shown page, with R3 */
    Theme theme;
};

extern Config config;

inline constexpr int32_t mostRows = 19;

/* The ranges of the numbers in Theme, with the normal look as initial values. */
namespace layout {

inline constexpr IntRange scale = {.min = 80, .max = 150, .step = 5, .initial = 115};
inline constexpr IntRange width = {.min = 560, .max = 1000, .step = 20, .initial = 700};
inline constexpr IntRange rows = {.min = 6, .max = mostRows, .step = 1, .initial = mostRows};
inline constexpr IntRange header = {.min = 70, .max = 300, .step = 10, .initial = 190};
inline constexpr IntRange row = {.min = 44, .max = 80, .step = 2, .initial = 56};
inline constexpr IntRange radius = {.min = 0, .max = 40, .step = 2, .initial = 15};
inline constexpr IntRange offsetX = {.min = -1600, .max = 1600, .step = 20, .initial = 0};
inline constexpr IntRange offsetY = {.min = -260, .max = 1200, .step = 10, .initial = 0};

} // namespace layout

/* For choice items. */
extern const char *const anchorNames[];
extern const char *const openLeftNames[];
extern const char *const openRightNames[];

/* Sizes and position, without the colors and buttons. */
void resetLayout();

/* Colors of the title and selection bars at their left and right edges (0xRRGGBB). */
struct Accent {
    uint32_t left;
    uint32_t right;
};

/* Provided by menu/theme.cpp: the color themes to choose from, in the same order. The names end with nullptr. */
extern const Accent accents[];
extern const char *const accentNames[];

} // namespace ol
