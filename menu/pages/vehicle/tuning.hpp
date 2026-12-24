#pragma once

#include "ol/ol.hpp"

/* Paint, and the parts under the bonnet. */
extern const ol::Page paintPage;
extern const ol::Feature tuningFeature;

/* The best brakes, engine and gearbox, for as long as it is on. */
extern bool maxPerformance;

void paintRandomly(const ol::Vehicle &vehicle);

/* The best performance parts, with random bodywork, rims and paint. */
void customise(const ol::Vehicle &vehicle);

/* The same for the cars around the player, with chrome paint, for good. */
void maxOutNearby();
