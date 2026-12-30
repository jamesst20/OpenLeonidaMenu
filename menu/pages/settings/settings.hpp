#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows allOffRows;
extern const Rows lookSettingRows;
extern const Rows shortcutRows;
extern const Rows buttonRows;
extern const Rows connectionRows;
extern const ol::Page layoutPage;
extern const ol::Page colorsPage; /* Colours & fonts */

/* Turns off every toggle that is off at first, and every choice that can leave the game as it is, and gives the
 * player their own face back. Other choices and numbers stay. */
void switchAllOff();

/* Switches on again what the last one switched off, unless the user changed it since. */
void undoAllOff();

/* Switches them off when another build of the menu takes the place of this one. The settings keep them on. Lists them
 * on quick access too. */
extern const ol::Feature allOffFeature;

/* What is on quick access at first */
extern const ol::Feature firstShortcutsFeature;
