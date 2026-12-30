#pragma once

#include "animations/clip.hpp"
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

/* Loads and plays a clip on explicit people with the settings of the animations page. */
void playClipOn(const Clip &clip, ol::List<const ol::Person> people);

/* Adds or removes the last played clip as a favourite. */
extern const ol::Item favouriteClipItem;

/* Lets the player pick two animations to start together with a partner. */
extern const ol::Item syncPartnerItem;
