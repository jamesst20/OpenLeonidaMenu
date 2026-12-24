#pragma once

#include "ol/ol.hpp"

/* How the vehicle the player drives behaves. Another vehicle gets its own values back. */
extern const ol::Page handlingPage;
extern const ol::Feature handlingFeature;

extern bool driftMode;
extern bool noSpeedCap;

inline constexpr auto handlingNeeds = ol::listOf<menu::addresses::vehicleHandling, ol::addresses::entityObject>;
