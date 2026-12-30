#pragma once

#include "ol/ol.hpp"

/* How well Jason and Lucia get along. */
namespace relationship {

extern int32_t points;
inline constexpr ol::IntRange pointRange = {.min = 0, .max = 100, .step = 5};
void changePoints();

extern int32_t tier;
extern const char *const tierNames[];
extern const ol::Icon tierIcons[];
void changeTier();

/* Asks first, then clears story cooldowns, raises relationship if needed, sobers both characters and marks home. */
void askIntimacyReady();

/* Call every frame. Updates the values above, and finishes a change. */
void update();
void reset();

} // namespace relationship

inline constexpr auto relationshipNeeds =
    ol::listOf<menu::addresses::relationship, menu::natives::relationshipPoints, menu::natives::relationshipSetPoints,
               menu::natives::relationshipSetTier, menu::natives::relationshipSetMax,
               menu::natives::relationshipSetMin>;

inline constexpr auto intimacyNeeds =
    ol::listOf<relationshipNeeds, menu::natives::relationshipState, menu::natives::relationshipGain,
               menu::natives::conditionActive, menu::natives::conditionClear, menu::natives::locationClosest,
               menu::natives::locationPlace, menu::natives::statModeActive, menu::natives::pedClearDrunk,
               menu::natives::partnerPed, menu::natives::setWaypoint, ol::natives::entityPosition>;
