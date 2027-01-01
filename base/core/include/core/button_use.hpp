#pragma once

#include "ol/input.hpp"

/* Who has which buttons. When two want the same ones, the menu goes first, then the quick wheel, then what
 * keepButtonsFree() tells about, and the hotkeys last. */

namespace ol {

constexpr bool areAllHeld(uint32_t held, uint32_t buttons) {
    return buttons != 0 && (held & buttons) == buttons;
}

/* In this frame, the last of these buttons went down. */
constexpr bool isCompleted(const Input &input, uint32_t buttons) {
    return areAllHeld(input.held, buttons) && input.isPressed(buttons);
}

/* The one beside the menu that has all of these among its buttons, or nullptr. */
const UsedButtons *otherUserOf(uint32_t buttons);

/* Whether all buttons of one of them are among these. */
bool areOthersInUse(uint32_t held);

void resetButtonUse();

} // namespace ol
