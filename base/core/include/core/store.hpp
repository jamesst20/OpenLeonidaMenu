#pragma once

#include "ol/types.hpp"

/*
 * The settings of the base and of every feature, as `key=value` lines. Blank lines, lines starting
 * with `#`, unknown keys and values that fail to parse are ignored, so an old or hand-edited file
 * never breaks loading.
 */

namespace ol {

/* Gives every setting its initial value, then the one found in the text. */
void loadSettings(const char *text, size_t length);

/* When a setting changed since the last load or save, returns the text to save. */
const char *changedSettings(size_t &length);

} // namespace ol
