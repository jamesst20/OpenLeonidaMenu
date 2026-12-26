#pragma once

#include "ol_loader/game.hpp"

namespace ol::loader {

/* Writes what the game's memory looks like to the log. Changes nothing. */
void diagnose(const Game &game);

/* The system can say yes and copy nothing when code may only be run. */
bool isCodeReadable(const Game &game);

/* Compares the list of addresses with the game's own pointers to its code, which are in its data. */
bool checkRoutines(const Game &game);

} // namespace ol::loader
