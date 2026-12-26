#pragma once

#include "ol/ol.hpp"

/* Something the phone can scan, and what to point it at. */
struct ScanTarget {
    const char *name = "";
    const char *what = "";
    const char *hint = ""; /* where to look, or nothing */
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F; /* of the ground there, about */
    bool isInside = false;
    ol::Vec3 view; /* a spot that was tried in the game, or zeros */
};

/* Landmarks, curiosities, sculptures, No Flusher tags, billboards and street art. */
extern const ol::List<const ol::List<const ScanTarget>> scanLists;
