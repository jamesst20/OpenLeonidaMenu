#pragma once

#include "ol/ol.hpp"

/* Parts of the world that the game only shows in some missions. */

struct HiddenMap {
    static constexpr float noHeight = -1000.0F; /* only the place on the map is known */

    const char *name = "";
    uint64_t id = 0;
    ol::Vec3 floor;
    int32_t neighbour = 0; /* the first one in mapNeighbours */
    int32_t off = 0;       /* how many of them are in the way */
    int32_t on = 0;        /* how many of them, after those, belong to it */
};

struct MapGroup {
    static constexpr int32_t most = 274; /* maps in the largest one */

    const char *name;
    int32_t first;
    int32_t count;
};

extern const ol::List<const HiddenMap> hiddenMaps;
extern const ol::List<const uint64_t> mapNeighbours;
extern const ol::List<const MapGroup> mapGroups;
