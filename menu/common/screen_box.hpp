#pragma once

#include "ol/ol.hpp"

/* Marks around things in the world, for one frame. */

/* A part of the screen, from 0 to 1. */
struct ScreenBox {
    float left = 1.0F;
    float top = 1.0F;
    float right = 0.0F;
    float bottom = 0.0F;

    /* Makes room for a place in the world. Returns false when it is not on the screen. */
    bool include(const ol::Vec3 &place);
};

/* `line` is how thick it is on the stage. */
void drawOutline(const ScreenBox &box, uint32_t color, float line = 4.0F);

/* Below the box, in the middle. */
void writeBelow(const ScreenBox &box, const char *text, uint32_t color);

inline constexpr auto screenBoxNeeds = ol::listOf<menu::natives::screenPosition, menu::natives::drawBar>;
