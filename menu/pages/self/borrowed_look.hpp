#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* Looks like somebody else, but stays Jason or Lucia for the game: what they wear are still their own pieces, which
 * only look different. For a whole other person see model.hpp. */
extern const Rows borrowedLookRows;
extern const ol::Feature borrowedLookFeature;

/* How tall the one is whose look the player has, 1 for the usual height, or 0 for the player's own. */
float borrowedHeight();
