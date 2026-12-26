#pragma once

#include "ol/types.hpp"

namespace ol::detail {

struct GameOutfit {
    uint64_t id;
    uint32_t variant;
};

/* Passed by value to the outfit loader; shared with host test callbacks. */
struct OutfitLoadOptions {
    uint64_t zero[8];
};
static_assert(sizeof(OutfitLoadOptions) == 64);

} // namespace ol::detail
