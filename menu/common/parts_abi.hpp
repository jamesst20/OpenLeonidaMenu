#pragma once

#include "ol/types.hpp"

namespace menu::abi {

/* Passed by value by the game when loading a list of wardrobe parts. */
struct PartListLoadOptions {
    uint64_t zeros[8] = {};
};
static_assert(sizeof(PartListLoadOptions) == 64);

} // namespace menu::abi
