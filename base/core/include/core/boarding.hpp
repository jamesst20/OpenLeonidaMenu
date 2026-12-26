#pragma once

/* The work behind Player::enter, which takes some frames. */

namespace ol {

void resetBoarding();

/* Call once per game frame while the player can play. */
void updateBoarding();

} // namespace ol
