#pragma once

#include "ol/ol.hpp"

/* One heading of the map legend, with its lists. */
struct PlaceSection {
    const char *name = "";
    uint32_t icon = 0;
    ol::List<const ol::CatalogGroup> groups;
};

extern const ol::List<const PlaceSection> placeSections;

/* Where an entry of these groups is. Some have no height: theirs is far below the world. */
ol::Vec3 spotOf(const ol::CatalogEntry &entry);
