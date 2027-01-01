#pragma once

#include "ol/feature.hpp"

/*
 * Ways for the player to have a row of the menu at hand. Triangle on a row opens "Add to", with those that the menu
 * has: list their features, and link their pages.
 *
 *     const Feature *const features[] = {&quickAccessFeature, &hotkeysFeature, &quickWheelFeature, &pinsFeature, ...};
 *     Submenu("Quick access", quickAccessPage),
 *     Submenu("Hotkeys", hotkeysPage),
 *
 * See quick_wheel.hpp for the wheel. Rows of a page that has others each time cannot be added: see Page::keepsRows and
 * Page::hasFixedRows.
 */

namespace ol {

/* One page with rows from all over the menu, which work there as in their own place: those that the player added, then
 * what is on now, then the last ones that the player used. */
extern const Feature quickAccessFeature;
extern Page quickAccessPage;

/* What is on it until the player changes that. Call it from a feature's `init` with their paths, such as
 * "player/god_mode", which are the names of the rows: see Item::id. */
void startQuickAccessWith(List<const char *const> first);

/* Lists what is on now, for the player to switch off. Only the menu knows which of its switches those are, as others
 * are about how something works. `each` calls `add` for every one of them, with the page that it is on and the row
 * itself, not a copy. It must not open a page. Call this from a feature's `init`. */
using AddActiveRow = void (*)(const Page &page, const Item &item);
void showActiveRows(void (*each)(AddActiveRow add));

/* Rows that the player uses while the menu is closed: with R3 and R1 held and one more button, or with what they chose
 * in place of R3 and R1. */
extern const Feature hotkeysFeature;
extern Page hotkeysPage;

/* Whether a hotkey that the player uses has exactly these buttons. */
bool isHotkey(uint32_t buttons);

/* Gives a button of buttons:: a row, unless it has one already. */
void offerHotkey(uint32_t button, const char *path);

/* Rows that come first on their own page. */
extern const Feature pinsFeature;

} // namespace ol
