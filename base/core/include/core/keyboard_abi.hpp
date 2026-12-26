#pragma once
#include "core/keyboard.hpp"
namespace ol::detail {
/* What the game needs to open it. */
struct KeyboardRequest {
    int32_t kind = 0;  /* for any text */
    int32_t user = -1; /* the one who plays */
    const char16_t *title = nullptr;
    uint64_t reserved = 0;
    const char16_t *start = nullptr;
    int32_t mostLetters = longestTyped;
    int32_t language = -1; /* the console's */
    int32_t reserved2[2] = {-1, 2};
};

static_assert(sizeof(KeyboardRequest) == 0x30, "requests for the keyboard must match the game");

} // namespace ol::detail
