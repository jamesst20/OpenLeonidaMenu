#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* Play as somebody else. */
extern const Rows bodyAndOutfitRows;
extern const Rows resetOutfitRows;
extern const Rows modelRows;
extern const Rows modelOptionRows;
extern const ol::Feature modelFeature;

/* Whether the player looks like somebody else. The game does not notice that for most models. */
bool hasOtherModel();

/* Whether the game made the player anew since the last change of the model, such as for a save. They mostly have their
 * own body again then, even when hasOtherModel() still says otherwise, but after a death they may not. */
bool isPlayerNew();
