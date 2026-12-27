#pragma once

#include "ol/menu.hpp"
#include "ol/settings.hpp"
#include "ol/text.hpp"
#include "ol/types.hpp"

/*
 * The settings of the base and of every feature, as `key=value` lines. Blank lines, lines starting
 * with `#`, unknown keys and values that fail to parse are ignored, so an old or hand-edited file
 * never breaks loading. Lines with unknown keys are written again as they were: they are from another
 * version of the menu, which would otherwise lose them.
 */

namespace ol {

/* Gives every setting its initial value, then the one found in the text. The text has to stay in memory. */
void loadSettings(const char *text, size_t length);

/* The setting that keeps a variable, or nullptr. */
const Setting *settingFor(const void *value);

/* The setting behind a number or a choice, which knows its normal value, or nullptr. */
const Setting *settingFor(const Item &item);

/* True once after a setting changed since the last load. */
bool haveSettingsChanged();

/* The text to save. Returns how much of it is whole lines. */
size_t writeSettings(TextWriter &out);

} // namespace ol
