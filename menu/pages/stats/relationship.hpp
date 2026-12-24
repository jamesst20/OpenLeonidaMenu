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

/* Call every frame. Updates the values above, and finishes a change. */
void update();

} // namespace relationship

inline constexpr auto relationshipNeeds =
    ol::listOf<menu::addresses::relationship, menu::natives::relationshipPoints, menu::natives::relationshipSetPoints,
               menu::natives::relationshipSetTier, menu::natives::relationshipSetMax,
               menu::natives::relationshipSetMin>;
