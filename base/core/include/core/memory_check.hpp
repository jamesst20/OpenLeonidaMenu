#pragma once

#include "ol/types.hpp"

/* Asks the system whether the game's memory is really there, once per page and frame. For now it only tells the log
 * what it would refuse; whether memory may be read is up to the range of its address. It does not run when the system's
 * answers are not as expected. */

namespace ol {

/* Tries the system's answers and how long they take, and tells the log. Features may read memory after it. */
void startMemoryCheck();

/* The game may give memory back at any time, so what is known only holds for one frame. */
void forgetPages();

void resetMemoryCheck();

} // namespace ol
