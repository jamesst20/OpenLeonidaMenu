#pragma once

#include "ol/ol.hpp"

/* Player Model Menu: play as somebody else. */
extern const ol::Page modelPage;
extern const ol::Feature modelFeature;

/* Whether the player looks like somebody else. The game does not notice that for most models. */
bool hasOtherModel();

/* Whether the game made the player anew since the last change of the model, such as for a save. They mostly have their
 * own body again then, even when hasOtherModel() still says otherwise, but after a death they may not. */
bool isPlayerNew();
