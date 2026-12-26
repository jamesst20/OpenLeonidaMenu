#pragma once

#include "ol/ol.hpp"

extern const ol::Page movesPage;
extern const ol::Feature movesFeature;

namespace moves {

/* Call every frame while the player is on foot, alive and not flying. */
void update(const ol::Player &player);

/* Ends slow motion and the jumps in the air, which are not switches. */
void stop();

} // namespace moves
