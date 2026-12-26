#pragma once

#include "ol/native.hpp"

/* The console's own keyboard, for a text that the player types. */

namespace ol {

/* In letters, of which each may take 3 bytes. */
inline constexpr int32_t longestTyped = 40;

/* Opens the keyboard with a title, and with a text to start from. `done` gets what the player typed when they confirm
 * it, and is not called when they cancel. Returns false when the keyboard cannot open now. */
bool typeText(const char *title, const char *start, void (*done)(const char *text));

/* Whether the keyboard is open. */
bool isTyping();

inline constexpr auto typingNeeds = listOf<addresses::keyboardOpen, addresses::keyboardState, addresses::keyboardBusy,
                                           addresses::keyboardText, addresses::systemScreen>;

} // namespace ol
