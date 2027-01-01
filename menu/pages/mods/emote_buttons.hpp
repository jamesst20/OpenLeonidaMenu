#pragma once

#include "ol/ol.hpp"

/* VI Emotes opens its wheel with R3 and D-pad Left at first, as the menu does with its own. So it gets other buttons
 * before it starts, in its settings file. */
namespace emoteButtons {

inline constexpr const char *file = "scripts/.data/vi_emotes.json";

struct Choice {
    const char *name = nullptr; /* such as "R3 + D-pad Down", or nullptr when all may stay as it is */
};

using IsUsed = bool (*)(uint32_t buttons);

/* `saved` is what the file has, or empty when there is none. When the emotes still have their first buttons, and these
 * are among the ones that are taken, this writes the file with other ones. Hotkeys keep theirs too when others are
 * left, or else they make room. */
Choice choose(const char *saved, ol::List<const uint32_t> taken, IsUsed isHotkey, ol::TextWriter &out);

} // namespace emoteButtons
