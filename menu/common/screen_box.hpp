#pragma once

#include "ol/ol.hpp"

/* Marks around things in the world, for one frame. */

/* A place on the screen, from 0 to 1. */
struct ScreenPoint {
    float x = 0.0F;
    float y = 0.0F;
};

/* Returns false when it is not on the screen. */
bool findPoint(const ol::Vec3 &place, ScreenPoint &point);

/* `line` is how thick it is on the stage. */
void drawLine(const ScreenPoint &from, const ScreenPoint &to, uint32_t color, float line = 4.0F);
void drawDot(const ScreenPoint &middle, float size, uint32_t color);

struct ScreenCircle {
    ScreenPoint middle;
    float radius = 0.0F; /* of the height of the screen */
};

void drawCircle(const ScreenCircle &circle, uint32_t color, float line = 4.0F);

/* A part of the screen, from 0 to 1. */
struct ScreenBox {
    float left = 1.0F;
    float top = 1.0F;
    float right = 0.0F;
    float bottom = 0.0F;

    /* Makes room for a place in the world. Returns false when it is not on the screen. */
    bool include(const ol::Vec3 &place);
};

void drawOutline(const ScreenBox &box, uint32_t color, float line = 4.0F);

/* Where a slim bar above that place is. `metre` is how long one is there, as a part of the height of the screen:
 * the bar is wider for who is near, within limits. */
ScreenBox meterAbove(const ScreenPoint &place, float metre);

/* A bar that fills from the left, on a dark back. `part` is from 0 to 1. */
void drawMeter(const ScreenBox &meter, float part, uint32_t color);

/* Below the box, in the middle. */
void writeBelow(const ScreenBox &box, const char *text, uint32_t color);

inline constexpr auto screenBoxNeeds = ol::listOf<menu::natives::screenPosition, menu::natives::drawBar>;
