#pragma once

#include "animations/clip.hpp"

/* Clips in the settings, by the hashes of their file and name, so that they stay when the lists change. */
namespace favouriteClips {

inline constexpr int32_t most = 32;

extern uint32_t numbers[most * 2]; /* the free places are at the end */

[[nodiscard]] int32_t size();
[[nodiscard]] Clip at(int32_t place);

/* Adds it, or removes it when it is there already. */
void change(const Clip &clip);

} // namespace favouriteClips

/* The name that the lists have for it. */
const char *nameOf(const Clip &clip);
