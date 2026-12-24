#pragma once

#include "ol/types.hpp"

namespace ol {

/* The running game, such as "01.003.001" and "PPSA01547". */
const char *gameVersion();
const char *gameTitle();

/* True from the moment the player can play until the next loading screen. */
bool isInPlay();

/* Game frames since the menu was loaded. */
uint32_t frameNumber();

/* How long the last frame took. */
float frameSeconds();

/* Microseconds since the game started, or 0 without a clock. */
uint64_t clockMicroseconds();

/* In degrees Celsius, or 0 while it is not known. The chip is the CPU and the GPU together. */
int32_t cpuTemperature();
int32_t chipTemperature();

/* Of the console's fan in percent of what it can do, or 0 while it is not known. */
int32_t fanSpeed();

/* Shows a text in the game's own help box, which understands codes such as ~b~ (blue), ~s~ (normal)
 * and ~n~ (new line). A text that is still on the screen is not added again. Returns false while
 * the game cannot show one. */
bool showHelp(const char *text);

} // namespace ol
