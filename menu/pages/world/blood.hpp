#pragma once

#include "ol/ol.hpp"

/* More blood when somebody near the player gets hurt. */
namespace blood {

inline constexpr const char *names[] = {"Normal", "More", "A lot", "Far too much", nullptr};

extern int32_t amount;

} // namespace blood

extern const ol::Feature bloodFeature;

inline constexpr auto bloodNeeds = ol::listOf<ol::nearbyNeeds, ol::particleNeeds, ol::natives::entityHealth>;
