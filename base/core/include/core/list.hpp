#pragma once

#include "ol/types.hpp"

namespace ol {

/* The entries of one kind, from a list that is sorted by kind. */
template <typename Info, typename Kind> constexpr List<Info> partOf(List<Info> all, Kind kind) {
    int32_t first = 0;
    while (first < all.size() && all[first].kind != kind) {
        first++;
    }
    int32_t end = first;
    while (end < all.size() && all[end].kind == kind) {
        end++;
    }
    return {all.begin() + first, end - first};
}

} // namespace ol
