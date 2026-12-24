#pragma once

#include "ol/ol.hpp"

/* What the lists call a model, or nullptr when it is not in any of them. */
inline const char *nameIn(ol::List<const ol::CatalogGroup> groups, uint64_t model) {
    for (const ol::CatalogGroup &group : groups) {
        for (const ol::CatalogEntry &entry : group.entries) {
            if (entry.id == model) {
                return entry.name;
            }
        }
    }
    return nullptr;
}
