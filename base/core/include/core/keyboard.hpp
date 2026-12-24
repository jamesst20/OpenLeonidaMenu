#pragma once

#include "ol/keyboard.hpp"

namespace ol {

/* Forgets a keyboard that is open. */
void resetKeyboard();

/* Call once per game frame. */
void updateKeyboard();

} // namespace ol
