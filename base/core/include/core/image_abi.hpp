#pragma once
#include "ol/types.hpp"
namespace ol::detail {
struct ImageVec2 {
    float x, y;
};
struct ImageSize {
    uint32_t width, height;
};
static_assert(sizeof(ImageVec2) == 8);
static_assert(sizeof(ImageSize) == 8);
} // namespace ol::detail
