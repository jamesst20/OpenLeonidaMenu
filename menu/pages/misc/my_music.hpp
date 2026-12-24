#pragma once

#include "misc/radio.hpp"

/* My music: songs from a folder on the console, on a radio station of their own */
extern const ol::Page myMusicPage;
extern bool myMusicShuffle;

inline constexpr auto myMusicNeeds =
    ol::listOf<radioNeeds, ol::musicNeeds, menu::natives::radioSongTitle, menu::natives::radioSongArtist>;

/* Goes on with the next song. Call it in every frame. */
void updateMyMusic();
