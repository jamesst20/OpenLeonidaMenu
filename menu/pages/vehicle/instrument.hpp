#pragma once

#include "ol/box.hpp"
#include "ol/ol.hpp"

/* The speedometers that are drawn in the HUD, by the game's own user interface as the menu is. */
namespace instrument {

enum class Style : uint8_t { None, Street, Slim, Festival, Classic };

/* What one shows. The tick works it out, and the render thread draws it. */
struct Reading {
    Style style = Style::None;

    float x = 0.0F; /* of its left upper corner on the stage */
    float y = 0.0F;
    float size = 1.0F;

    uint32_t left = 0; /* the colours: usually, and near the end */
    uint32_t right = 0;

    int32_t speed = 0;
    const char *unit = "";

    bool hasRevs = false;
    float part = 0.0F; /* of the whole instrument, from 0 to 1: the engine, or else the speed */
    float end = 0.0F;  /* what the whole instrument stands for: revs per minute, or else a speed */

    bool hasGear = false;
    int32_t gear = 0; /* as in Dashboard */

    bool hasNitrous = false;
    float nitrous = 0.0F;
};

struct Colours {
    uint32_t left;
    uint32_t right;
};

/* Width and height at a size of 1. */
ol::Box extentOf(Style style);

/* Its own ones. */
Colours coloursOf(Style style);

/* From pink to amber for a ring, and pink up to its own red part for any other. */
Colours horizonOf(Style style);

/* Shows it for this frame. Call it again every frame, from the tick. */
void show(const Reading &reading);

void reset();

/* For the hooks of a feature with these names. */
void render();
void hudGone();
void leaveHud();

} // namespace instrument
