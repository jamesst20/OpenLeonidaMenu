#pragma once

#include "ol/ol.hpp"

/* Player Model Menu: play as somebody else. */
extern const ol::Page modelPage;
extern const ol::Feature modelFeature;

/* Whether the player looks like somebody else. The game does not notice that for most models. */
bool hasOtherModel();
