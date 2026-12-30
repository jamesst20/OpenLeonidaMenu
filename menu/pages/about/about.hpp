#pragma once

#include "ol/ol.hpp"

extern const ol::Page aboutPage;

/* Such as "v1.2.0", for the rows that lead there. */
void writeMenuVersion(ol::TextWriter &out);
