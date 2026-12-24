#pragma once

#include "ol/ol.hpp"

/* What the game keeps about how a vehicle drives. Vehicles of one model may share it. */

/* The part of a vehicle's handling with these numbers, or 0. */
uintptr_t handlingSection(uintptr_t vehicle, ol::AddressId kind);

/* Grip, brakes and steering, which any vehicle can take over from another one. */
class WheelHandling {
  public:
    static WheelHandling of(uintptr_t section);

    void writeTo(uintptr_t section) const;

    /* Whether the section has these numbers, besides the ones that the Handling page changes. */
    [[nodiscard]] bool isIn(uintptr_t section) const;

    explicit operator bool() const { return axleCount_ > 0; }

  private:
    static constexpr int32_t mostAxles = 4;

    /* From here on there are only numbers, and no pointers. */
    static constexpr uintptr_t sharedPlace = 0x8;
    struct Shared {
        uint32_t steering[2];
        uint32_t unchanged[0x29]; /* what no slider changes */
        uint32_t others[0x41];
    };

    static constexpr uintptr_t axleList = 0x1f8;
    static constexpr uintptr_t axleSize = 0x34;
    static constexpr uintptr_t axlePlace = 0x8;
    struct Axle {
        uint32_t numbers[0xb];
    };

    static_assert(sharedPlace + offsetof(Shared, others) == 0xb4, "the first number after it that a slider changes");
    static_assert(sharedPlace + sizeof(Shared) == 0x1b8 && axlePlace + sizeof(Axle) == axleSize,
                  "handling must match the game");

    static int32_t axlesIn(uintptr_t section);

    Shared shared_ = {};
    Axle axles_[mostAxles] = {};
    int32_t axleCount_ = 0;
};
