#pragma once

#include "ol/ol.hpp"

/* The shakes of the camera that the game has loaded, by the hash of their name. */

/* A muted shake does nothing when the game plays it. The game forgets this when it loads the shakes again, so repeat it
 * now and then. */
void muteShakes(ol::List<const uint32_t> names, bool muted);

inline constexpr auto shakeNeeds = ol::listOf<menu::addresses::cameraShakes>;
