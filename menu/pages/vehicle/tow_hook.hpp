#pragma once

#include "vehicle/tow_gear.hpp"

/* What the player's vehicle tows stays on it. A row of the Protection page. */
extern bool holdsTow;
extern const ol::Feature towHookFeature;

inline constexpr auto towHookNeeds = TowGear::needs;
