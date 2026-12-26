#pragma once

#include "ol/types.hpp"

namespace menu::abi {

/* The map identity returned for a world object and passed to the door lookup. */
struct MapName {
    uint64_t halves[2];
};
static_assert(sizeof(MapName) == 16);

} // namespace menu::abi
