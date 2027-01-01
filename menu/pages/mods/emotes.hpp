#pragma once

#include "mods/mod_settings.hpp"

/* A page of this menu for VI Emotes, in place of the one that it publishes. That one is still there as its last row,
 * and has every setting. */
namespace emotes {

inline constexpr const char *modName = "VI-Emotes";

/* While the mod publishes what this page needs. */
ol::List<const ol::Item> rows();

/* All that the mod publishes, for whoever makes that page to fill. */
extern ol::Page originalPage;

/* Takes over what the mod has now. Returns false when something is missing, such as after an update of the mod: then
 * only its own page works. */
bool read(ModSettings &settings);

} // namespace emotes
