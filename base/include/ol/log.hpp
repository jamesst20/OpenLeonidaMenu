#pragma once

namespace ol {

/* Adds a line to loader.log in the menu's data folder. Only the last few lines written in the same
 * instant are kept, so log events, not every frame. */
void log(const char *message);

} // namespace ol
