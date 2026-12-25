#pragma once

#include "ol/nearby.hpp"

/* The game's own objects, for going through many of them quickly. */

namespace ol {

/* Who made it, or 0. */
uint32_t originOf(uintptr_t object);

/* The game's number for it, or 0. */
uint32_t numberOf(uintptr_t object);

} // namespace ol
