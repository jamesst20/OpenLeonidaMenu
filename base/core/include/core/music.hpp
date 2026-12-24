#pragma once

#include "ol/music.hpp"

namespace ol {

/* Puts the music in the place of what a sound of the game made, if it is one to replace. */
void playMusicInto(uintptr_t sound);

/* For a new start of the core. */
void resetMusic();

} // namespace ol
