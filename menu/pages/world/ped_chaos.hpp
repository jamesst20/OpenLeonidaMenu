#pragma once

#include "ol/ol.hpp"

/* The part of the Chaos page about the people nearby. */
namespace pedChaos {

extern int32_t choice;
extern const char *const names[];

/* Gives everybody nearby a gun. */
void armNearby();

} // namespace pedChaos

extern const ol::Feature pedChaosFeature;
