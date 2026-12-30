#pragma once

#include "ol/ol.hpp"

extern const ol::Page aboutPage;

/* Such as "v1.2.0", for the row that leads to the settings. */
void writeMenuVersion(ol::TextWriter &out);

/* For the rows on the way to the newest version. */
bool hasUpdate(const ol::Item &item);
