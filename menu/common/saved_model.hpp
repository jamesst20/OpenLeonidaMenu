#pragma once

#include "ol/ol.hpp"

/* The settings keep a model as the two halves of its hash. */

inline uint64_t modelAt(ol::List<const uint32_t> numbers, int32_t place) {
    return (static_cast<uint64_t>(numbers[place * 2]) << 32U) | numbers[(place * 2) + 1];
}

inline void putModel(ol::List<uint32_t> numbers, int32_t place, uint64_t model) {
    numbers[place * 2] = static_cast<uint32_t>(model >> 32U);
    numbers[(place * 2) + 1] = static_cast<uint32_t>(model);
}
