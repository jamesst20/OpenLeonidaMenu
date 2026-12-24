#pragma once

#include "common/fight.hpp"

/* People on the street come running and cheer at the player. */
extern bool fansOn;
extern const ol::Feature fansFeature;

inline constexpr auto fansNeeds = ol::listOf<ol::nearbyNeeds, menu::natives::pedGroup, menu::natives::pedIgnoreEvents,
                                             menu::natives::pedDo, ol::natives::pedWalkTo, ol::natives::pedStopTasks>;
