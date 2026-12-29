#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* How the vehicle the player drives behaves. Another vehicle gets its own values back. */
extern const Rows handlingRows;
extern const ol::Feature handlingFeature;

extern bool driftMode;
extern bool noSpeedCap;

inline constexpr auto handlingNeeds = ol::listOf<menu::addresses::vehicleHandling, ol::addresses::entityObject>;
