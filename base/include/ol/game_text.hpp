#pragma once

#include "ol/types.hpp"

namespace ol {

/* A text of the game in the player's language, by its key: gameText(textKeyOf("...")). It is nullptr when the game has
 * not loaded such a text. The game can unload it later, so ask again instead of keeping it. */
const char *gameText(uint32_t key);

/*
 * One of the game's files with texts. Texts that belong together are in the same one, so a list of hundreds is much
 * faster to read this way:
 *
 *     const TextFile songs = TextFile::with(textKeyOf("1001S"));
 *     const char *title = songs.text(textKeyOf("1002S"));
 *
 * Do not keep it for another frame, because the game can unload it.
 */
class TextFile {
  public:
    constexpr TextFile() = default;

    /* The file that has this text, or an empty one. */
    static TextFile with(uint32_t key);

    explicit constexpr operator bool() const { return groups_ != 0; }

    /* nullptr when it is not in this file. */
    [[nodiscard]] const char *text(uint32_t key) const;

  private:
    constexpr TextFile(uintptr_t first, uint32_t groups) : first_(first), groups_(groups) {}

    uintptr_t first_ = 0;
    uint32_t groups_ = 0;
};

} // namespace ol
