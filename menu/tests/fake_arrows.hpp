#pragma once

#include "common/arrow.hpp"
#include "game.hpp"

#include <cstdint>
#include <cstring>
#include <vector>

/* Keeps the arrows that the menu wants to have in the world. */
class FakeArrows {
  public:
    struct Shown {
        ol::Vec3 place;
        float size;
        uint32_t color; /* as in themes, without how solid it is */
    };

    static inline std::vector<Shown> shown;

    static void use() {
        shown.clear();
        ol::test::put(menu::addresses::markerShow, show);
    }

    /* How many the next frame has. */
    static int32_t inAFrame() {
        shown.clear();
        ol::test::frame();
        return static_cast<int32_t>(shown.size());
    }

  private:
    template <typename T> static T read(const uint8_t *marker, size_t place) {
        T value;
        std::memcpy(&value, marker + place, sizeof value);
        return value;
    }

    static void show(const uint8_t *marker) {
        const auto color = read<uint32_t>(marker, 0x54);
        shown.push_back({.place = read<ol::Vec3>(marker, 0),
                         .size = read<float>(marker, 0x38),
                         .color = ((color & 0xFFU) << 16U) | (color & 0xFF00U) | ((color >> 16U) & 0xFFU)});
    }
};
