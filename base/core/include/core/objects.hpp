#pragma once

#include "ol/entity.hpp"

/* The game's own objects, for going through many of them quickly. */

namespace ol {

/* The model an object was made from, or 0. */
uint64_t modelOf(uintptr_t object);

/* The game's number for it, or 0. */
uint32_t numberOf(uintptr_t object);

} // namespace ol
