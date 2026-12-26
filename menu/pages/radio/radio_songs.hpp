#pragma once

#include "radio/radio.hpp"

/* The songs of the stations, to choose one. */
extern ol::Page stationSongsPage;
extern ol::Page allSongsPage;

/* Room for the rows of a page with songs. Only one such page is open at a time. */
inline constexpr int32_t mostSongRows = 160;
extern ol::Item songRowItems[mostSongRows];

/* Goes on with the next song of the station that is on. */
void skipSong();

/* Starts the song that was chosen once the radio is ready for it. Call it in every frame, also in loading screens, so
 * that no station stays held. */
void updateSongRequest();

inline constexpr auto songPlayNeeds =
    ol::listOf<menu::natives::radioTrack, menu::natives::radioHold, menu::natives::radioRelease,
               menu::addresses::radioPlay, menu::addresses::radioStream, menu::values::streamKeepsTime,
               ol::addresses::inventoryLock, ol::addresses::lockEnter, ol::addresses::lockLeave>;
inline constexpr auto songNeeds = ol::listOf<songPlayNeeds, menu::addresses::modelData, menu::values::stationLists>;
inline constexpr auto skipNeeds = ol::listOf<menu::natives::radioSkip, menu::natives::radioSongLeft>;
