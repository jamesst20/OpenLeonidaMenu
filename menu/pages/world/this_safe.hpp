#pragma once

#include "ol/ol.hpp"

/* Teaches the character that is played the code of the nearest safe, and tells the player what it is. */
void learnThisSafe();

inline constexpr auto thisSafeNeeds =
    ol::listOf<ol::nearbyNeeds, menu::addresses::objectLockPart, menu::natives::objectLock,
               menu::natives::safeCodeDigits, menu::natives::safeCodeKnown, menu::natives::safeCodeTeach,
               menu::natives::pedCharacter>;
