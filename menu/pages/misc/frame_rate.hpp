#pragma once

#include "ol/ol.hpp"

/* 60 FPS: the game waits between two frames until the time of one is over, and that time is a number in its data. */
extern bool sixtyFps;
extern const ol::Feature frameRateFeature;

/* How many frames the game shows in a second at most, as its data says right now. 30 while that is not known. */
int32_t frameRateLimit();

inline constexpr auto frameRateNeeds = ol::listOf<menu::addresses::frameTime, menu::addresses::shortestStep>;
