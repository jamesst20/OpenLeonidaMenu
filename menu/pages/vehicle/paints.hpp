#pragma once

#include "ol/ol.hpp"

/* The parts that give a vehicle its colour and finish. */

struct PaintColour {
    static constexpr int32_t layers = 6;
    static constexpr int32_t rainbow = 12; /* the first ones are in the order of a rainbow */

    const char *name;
    uint32_t color;
    uint32_t parts[layers];
};

struct PaintFinish {
    static constexpr int32_t layers = 3;
    static constexpr int32_t chrome = 6;

    const char *name;
    uint32_t parts[layers];
};

/* Which part each layer replaces. */
extern const ol::PartSlot paintLayers[PaintColour::layers];
extern const ol::PartSlot finishLayers[PaintFinish::layers];

extern const ol::List<const PaintColour> paintColours;
extern const ol::List<const PaintFinish> paintFinishes;
