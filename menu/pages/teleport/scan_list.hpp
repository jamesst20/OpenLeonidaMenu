#pragma once

#include "ol/ol.hpp"

/* Something the phone can scan, and what to point it at. */
struct ScanTarget {
    const char *name = "";
    const char *what = "";
    float x = 0.0F;
    float y = 0.0F;
    bool isInside = false;
    ol::Vec3 view; /* a spot that was tried in the game, or zeros */
};

/* Landmarks, curiosities and sculptures. */
extern const ol::List<const ol::List<const ScanTarget>> scanLists;
