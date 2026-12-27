#pragma once

#include "ol/ol.hpp"

/* A position for the settings, in tenths of a metre. All zero is an empty place. */
struct SavedPlace {
    static constexpr float unit = 0.1F;
    static constexpr ol::IntRange range = {.min = -200000, .max = 200000, .step = 1, .initial = 0};

    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;

    static SavedPlace of(const ol::Vec3 &position) {
        return {
            .x = static_cast<int32_t>(position.x / unit),
            .y = static_cast<int32_t>(position.y / unit),
            .z = static_cast<int32_t>(position.z / unit),
        };
    }

    [[nodiscard]] bool isEmpty() const { return x == 0 && y == 0 && z == 0; }

    [[nodiscard]] ol::Vec3 position() const {
        return ol::Vec3{.x = static_cast<float>(x), .y = static_cast<float>(y), .z = static_cast<float>(z)} * unit;
    }
};
