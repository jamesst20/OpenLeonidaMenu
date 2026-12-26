#pragma once

#include "ol/memory.hpp"
#include "ol/native.hpp"

namespace ol {

/* The game numbers what it is asked to do with an inventory, and has one number for what it refuses. */
inline bool isAccepted(uint32_t request) {
    return request != 0 && request != memory::read<uint32_t>(addresses::noRequest.get());
}

} // namespace ol
