#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

extern const Rows animationRows;
extern const Rows favouriteClipRows;
extern const Rows clipOptionRows;
extern const ol::Feature animationsFeature;

/* Stops the clip that is playing, including the Adult Menu clips. */
void stopClip();

/* Loads and plays a clip with the settings of the animations page. */
void playClip(const ol::CatalogEntry &entry);
