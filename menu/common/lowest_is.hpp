#pragma once

#include "ol/ol.hpp"

#include <stddef.h>

template <size_t size> struct Word {
    char text[size];

    // NOLINTNEXTLINE(google-explicit-constructor): so that lowestIs<"Off"> works
    explicit(false) constexpr Word(const char (&word)[size]) {
        for (size_t i = 0; i < size; i++) {
            text[i] = word[i];
        }
    }
};

/* For Number(...).shows(): a word in place of the lowest number, such as lowestIs<"Off"> for 0. */
template <Word word> void lowestIs(ol::TextWriter &out, const ol::Item &item) {
    const auto &[value, range, unit] = item.number();
    if (*value == range->min) {
        out.append(static_cast<const char *>(word.text));
    } else {
        out.append(*value, unit);
    }
}
