#pragma once

#include "ol/ol.hpp"

/* A model in the lists, or nullptr when it is not in any of them. */
inline const ol::CatalogEntry *entryIn(ol::List<const ol::CatalogGroup> groups, uint64_t model) {
    for (const ol::CatalogGroup &group : groups) {
        for (const ol::CatalogEntry &entry : group.entries) {
            if (entry.id == model) {
                return &entry;
            }
        }
    }
    return nullptr;
}

/* What the lists call it, or nullptr. */
inline const char *nameIn(ol::List<const ol::CatalogGroup> groups, uint64_t model) {
    const ol::CatalogEntry *const entry = entryIn(groups, model);
    return entry ? entry->name : nullptr;
}
