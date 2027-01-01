#pragma once

#include "ol/types.hpp"

namespace ol {

/* How the core asks the loader to lead a place in the game's code to a routine of the menu. Only the loader can change
 * code. The core fills in a request and sets its state to Asked, and the loader sets it to one of the last two. */
struct CodeHookBox {
    static constexpr int32_t capacity = 16;
    static constexpr int32_t mostCode = 16;

    enum class State : uint32_t { Free, Asked, Installed, Refused };

    struct Request {
        uint64_t place;
        uint64_t routine;
        uint8_t code[mostCode]; /* what the game has there */
        uint32_t codeSize;
        State state;
    };

    Request requests[capacity];
};

} // namespace ol
