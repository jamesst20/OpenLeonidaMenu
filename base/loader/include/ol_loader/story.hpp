#pragma once

#include "ol_loader/game.hpp"

namespace ol::loader {

/* Whether the story-mode HUD is loaded. Only reads the game. */
bool isStoryHudLoaded(const Game &game);

} // namespace ol::loader
