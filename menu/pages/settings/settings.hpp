#pragma once

#include "ol/ol.hpp"

extern const ol::Page settingsPage;
extern const ol::Page layoutPage;
extern const ol::Page colorsPage; /* Colours & Fonts */

/* Turns off every toggle that is off at first, and every choice that can leave the game as it is. Other choices and
 * numbers stay. */
void switchAllOff();

/* Hotkeys: one row of the menu for each button, while R3 is held */
extern const ol::Page hotkeysPage;
extern const ol::Feature hotkeysFeature;
