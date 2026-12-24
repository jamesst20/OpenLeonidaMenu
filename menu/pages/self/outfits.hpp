#pragma once

#include "ol/ol.hpp"

/* A model has only some of the variants. */
struct OutfitName {
    const char *name;
    uint32_t variant;
};

extern const ol::List<const OutfitName> outfitNames;
