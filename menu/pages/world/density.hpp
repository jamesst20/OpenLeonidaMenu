#pragma once

#include "ol/ol.hpp"

/* How many people and cars the game puts on the streets, in percent of normal. */
extern int32_t trafficPercent;
extern int32_t peoplePercent;

inline constexpr int32_t normalPercent = 100;
inline constexpr ol::IntRange trafficRange = {.min = 0, .max = 300, .step = 20, .initial = normalPercent};
inline constexpr ol::IntRange peopleRange = {.min = 0, .max = 160, .step = 20, .initial = normalPercent};

/* As much traffic as can be chosen, and streets that are full at once. */
extern bool packedStreets;

extern const ol::Feature densityFeature;

void fillStreets();

inline constexpr auto fillNeeds = ol::listOf<menu::natives::peopleFill, menu::natives::trafficFill>;
inline constexpr auto trafficDensityNeeds = ol::listOf<menu::natives::trafficDensity, menu::addresses::trafficScale>;
inline constexpr auto peopleDensityNeeds = ol::listOf<menu::natives::peopleDensity, menu::natives::streetPeopleDensity,
                                                      menu::natives::scenarioDensity, menu::addresses::gameLimits>;
