#pragma once

#include "ol/types.hpp"

namespace ol {

/* A text of the game in the player's language, by its key: gameText(textKeyOf("...")). It is nullptr when the game has
 * not loaded such a text. The game can unload it later, so ask again instead of keeping it. */
const char *gameText(uint32_t key);

} // namespace ol
