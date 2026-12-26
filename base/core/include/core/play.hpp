#pragma once

/* Tells real play apart from loading, including the flyover shown before the player appears. The
 * result is isInPlay(). */

namespace ol {

void resetPlay();

/* Call once per game frame. */
void updatePlay();

/* The pause menu stops the scripts, and updatePlay with them. The hooks for the controller and for drawing still run.
 */
bool isGamePaused();

} // namespace ol
