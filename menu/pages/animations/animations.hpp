#pragma once

#include "ol/ol.hpp"

extern const ol::Page animationsPage;
extern const ol::Feature animationsFeature;

/* Stops the clip that is playing, including the Adult Menu clips. */
void stopClip();

/* Loads and plays a clip with the settings of the Animations Menu. */
void playClip(const ol::CatalogEntry &entry);
