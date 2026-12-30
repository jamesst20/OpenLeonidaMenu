#pragma once

#include "ol/ol.hpp"

/* Whether there is at most that much between the boxes around two vehicles, in metres. */
bool areWithin(float gap, const ol::Vehicle &one, const ol::Vehicle &other);
