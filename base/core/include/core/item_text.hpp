#pragma once

#include "ol/types.hpp"

/* The texts that the game has for its items: weapons, parts and everything else in its catalog. */

namespace ol {

enum class ItemText : uint32_t {
    Name = 0x73186832,
    Finish = 0x00dca6e6, /* of a coating, such as polished or matt */
};

/* The key of such a text for gameText, or 0. */
uint32_t itemTextKey(uint32_t item, ItemText text);

} // namespace ol
