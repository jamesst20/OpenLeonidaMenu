#pragma once

#include "radio/radio.hpp"

/* The switches of the Radio Menu. */

extern bool radioOnFoot;
void updateRadioOnFoot();

/* 0 to leave the radios of other vehicles alone, or else one more than the place of a station in the list. */
extern int32_t everyCarStation;
void changeEveryCar();
void updateEveryCar();

inline constexpr ol::IntRange radioVolumeRange = {.min = 0, .max = 100, .step = 5, .initial = 100};
extern int32_t radioVolume;
void updateRadioVolume();

inline constexpr auto onFootNeeds = ol::listOf<radioNeeds, menu::natives::radioHeadphonesOn>;
inline constexpr auto everyCarNeeds = ol::listOf<radioNeeds, menu::natives::radioRequestFor, ol::nearbyNeeds>;
inline constexpr auto volumeNeeds =
    ol::listOf<menu::addresses::soundCategories, menu::addresses::soundControlAdd, menu::addresses::soundControlRemove>;
