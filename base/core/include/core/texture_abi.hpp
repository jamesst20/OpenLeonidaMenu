#pragma once
#include "ol/types.hpp"
namespace ol::detail {
struct TextureRequest {
    uint64_t reserved;
    uint32_t count;
    uint32_t reserved2;
    uint32_t stride;
    uint32_t reserved3[5];
    uint64_t texture;
};

static_assert(offsetof(TextureRequest, texture) == 0x28, "texture requests must match the game");
} // namespace ol::detail
