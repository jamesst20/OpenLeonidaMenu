#pragma once

#include "ol/ol.hpp"

/* What the player's vehicle tows stays on it. A row of the Protection page. */
extern bool holdsTow;
extern const ol::Feature towHookFeature;

inline constexpr auto towHookNeeds = ol::listOf<ol::Towing::needs, ol::natives::entityHeight>;
