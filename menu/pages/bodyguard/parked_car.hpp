#pragma once

#include "ol/ol.hpp"

/* The nearest empty car on the street that is at least that far away and allowed, or an empty one. It belongs to nobody
 * who would miss it, and is on the same floor as the player: one on another floor of a car park would not find its
 * way. */
ol::Vehicle findParkedCar(float nearest, bool (*isAllowed)(const ol::Vehicle &car) = nullptr);
