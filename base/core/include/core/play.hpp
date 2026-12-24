#pragma once

/* Tells real play apart from loading, including the flyover shown before the player appears. The
 * result is isInPlay(). */

namespace ol {

void resetPlay();

/* Call once per game frame. */
void updatePlay();

} // namespace ol
