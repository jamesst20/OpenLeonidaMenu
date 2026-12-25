#pragma once

#include "ol/ol.hpp"

/* More blood when somebody near the player gets hurt, or none at all. */
namespace blood {

inline constexpr const char *names[] = {"Normal", "More", "A lot", "Far too much", "None", nullptr};
inline constexpr int32_t none = 4;

extern int32_t amount;

} // namespace blood

extern const ol::Feature bloodFeature;

inline constexpr auto noBloodNeeds =
    ol::listOf<menu::addresses::bloodScale, menu::addresses::bloodSprayScale, menu::natives::pedCleanBlood,
               menu::natives::pedCleanMarks, menu::natives::groundCleanMarks, ol::natives::pedMaxHealth>;
inline constexpr auto bloodNeeds =
    ol::listOf<ol::nearbyNeeds, ol::particleNeeds, ol::natives::entityHealth, noBloodNeeds>;
