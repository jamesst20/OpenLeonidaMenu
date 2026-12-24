#pragma once

#include "ol/ol.hpp"

/* Paint, and the parts under the bonnet. */
extern const ol::Page paintPage;
extern const ol::Feature tuningFeature;

/* The best brakes, engine and gearbox, for as long as it is on. */
extern bool maxPerformance;

void paintRandomly(const ol::Vehicle &vehicle);

/* One colour of the rainbow after the other, for steps that count up. */
void paintRainbow(const ol::Vehicle &vehicle, uint32_t step);

/* The best performance parts, with random bodywork, rims and paint. */
void customise(const ol::Vehicle &vehicle);

/* The best performance parts and chrome paint, for good. */
void maxOut(const ol::Vehicle &vehicle);

/* The same for the cars around the player. */
void maxOutNearby();
