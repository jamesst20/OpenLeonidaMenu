#pragma once

#include "ol/ol.hpp"

extern const ol::Page playerPage;
extern const ol::Feature playerFeature;

/* Flying is not a setting, so that a new game never starts with it. */
void stopFlying();

/* The player stays on their feet for a moment, such as beside a push that others should feel. */
void bracePlayer();
