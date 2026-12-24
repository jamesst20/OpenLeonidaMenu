#pragma once

#include "ol/types.hpp"

namespace ol {

/* The English name of a vehicle part by the key of its text, or nullptr. The game has its own texts for parts in memory
 * only now and then. */
const char *englishPartName(uint32_t key);

} // namespace ol
