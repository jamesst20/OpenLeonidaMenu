#pragma once

/* The work behind Scheduler. */

namespace ol {

void resetTasks();

/* Runs what is due. Call once per game frame while the player can play. */
void updateTasks();

} // namespace ol
