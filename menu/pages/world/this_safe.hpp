#pragma once

#include "ol/ol.hpp"

using SafeCode = uint32_t;

/* Jason and Lucia each know their own codes. Of a code that changes, as at a bank, they know the new one only once they
 * learn it. */
bool knowsSafeCode(SafeCode code, const ol::Handle &person);

/* Returns whether the person knows it now. The game keeps what a character knows, not what only a person knows. */
bool teachSafeCode(SafeCode code, const ol::Handle &person);

inline constexpr auto teachSafeCodeNeeds =
    ol::listOf<menu::natives::safeCodeKnown, menu::natives::safeCodeTeach, menu::natives::pedCharacter>;

/* Teaches the character that is played the code of the nearest safe, and tells the player what it is. */
void learnThisSafe();

/* The same for the nearest keypad of a door. One that only the story opens has no code to learn; it is only shown. */
void learnThisKeypad();

/* Shows the code of such a story keypad once, each time that the player comes to one. For every frame. */
void showStoryKeypad();

inline constexpr auto storyKeypadNeeds =
    ol::listOf<menu::addresses::scriptObjects, menu::addresses::scriptServicesClass, menu::addresses::scriptListClass,
               menu::addresses::scriptDigitClass, menu::addresses::objectScripts, menu::addresses::objectScript,
               menu::addresses::keypadRecord, menu::natives::safeCodeDigits, ol::addresses::entityObject>;

inline constexpr auto thisKeypadNeeds = ol::listOf<storyKeypadNeeds, teachSafeCodeNeeds>;

inline constexpr auto thisSafeNeeds =
    ol::listOf<ol::nearbyNeeds, menu::addresses::objectLockPart, menu::natives::objectLock,
               menu::natives::safeCodeDigits, teachSafeCodeNeeds>;
