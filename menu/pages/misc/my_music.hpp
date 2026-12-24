#pragma once

#include "ol/ol.hpp"

/* My music: songs from a folder on the console, on a radio station of their own */
extern const ol::Page myMusicPage;
extern bool myMusicShuffle;

/* Goes on with the next song. Call it in every frame. */
void updateMyMusic();
