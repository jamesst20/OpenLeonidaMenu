#pragma once

#include "ol/feature.hpp"

/*
 * The quick wheel: up to eight rows of the menu around the middle of the screen, to use one without opening the menu.
 * The player fills it with Triangle on a row, holds R3 and a direction button to see it, points with the right stick
 * and lets go of the button. Circle closes it without using anything. To have it in a menu, list the feature and link
 * the page:
 *
 *     const Feature *const features[] = {&quickWheelFeature, ...};
 *     Submenu("Quick wheel", quickWheelPage),
 *
 * A row does there what Cross does with it in the menu. Rows that only show something, plain numbers, and rows of a
 * page with an `opened` function cannot go on it, unless that page says that it `hasFixedRows`.
 */

namespace ol {

extern const Feature quickWheelFeature;
extern Page quickWheelPage; /* has a row for each one on the wheel */

/* Whether it is on the screen. The game goes on, without the right stick. */
bool isQuickWheelOpen();

} // namespace ol
