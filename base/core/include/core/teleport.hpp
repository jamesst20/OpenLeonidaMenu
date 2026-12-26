#pragma once

/* The work behind Player::teleport, which takes some frames. */

namespace ol {

void resetTeleport();

/* Call once per game frame while the player can play. */
void updateTeleport();

} // namespace ol
