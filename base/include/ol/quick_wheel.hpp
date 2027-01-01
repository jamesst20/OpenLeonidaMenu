#pragma once

#include "ol/feature.hpp"

/*
 * The quick wheel: rows of the menu around the middle of the screen, to use one without opening the menu. It has five
 * pages with up to eight rows each. The player fills it with Triangle on a row (see shortcuts.hpp), holds R3 and a
 * direction button to see it, points with the right stick and lets go of the button. L1 and R1 go to another page, and
 * Circle closes it without using anything. To have it in a menu, list the feature and link the page:
 *
 *     const Feature *const features[] = {&quickWheelFeature, ...};
 *     Submenu("Quick wheel", quickWheelPage),
 *
 * A row does there what Cross does with it in the menu. Rows that only show something and plain numbers cannot go on
 * it.
 */

namespace ol {

extern const Feature quickWheelFeature;
extern const Page quickWheelPage;

/* Whether it is on the screen. The game nearly stands still, and does not get the right stick, L1 and R1. */
bool isQuickWheelOpen();

/* The buttons that open it when all of them are held, or 0 for a menu without it. */
uint32_t quickWheelButtons();

/* What something else uses, such as a program beside the game: each number is a few buttons that are held together. The
 * player can no longer choose one of these for the wheel, but one that it has already stays. A new list takes the place
 * of the last one. There is room for eight. */
void keepOffQuickWheel(List<const uint32_t> taken);

} // namespace ol
