#pragma once

/* Notices what happens and tells the features, for Events. */

namespace ol {

void resetWatcher();

/* Call once per game frame, also in loading screens. */
void updateWatcher();

} // namespace ol
