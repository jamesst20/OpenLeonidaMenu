#pragma once

#include "ol/ol.hpp"

/* What the game keeps about how a vehicle drives. Vehicles of one model may share it. */

/* The parts of a handling, each of its own kind. A vehicle or model that the game does not have has none. */
class HandlingSections {
  public:
    /* With what its parts and the menu changed. */
    static HandlingSections of(uintptr_t vehicle);

    /* What each new vehicle starts with. */
    static HandlingSections of(ol::VehicleModel model);

    /* Or 0. */
    [[nodiscard]] uintptr_t find(ol::AddressId kind) const;

  private:
    HandlingSections(uintptr_t sections, uint32_t count) : sections_(sections), count_(count) {}

    uintptr_t sections_;
    uint32_t count_;
};

inline constexpr auto modelHandlingNeeds =
    ol::listOf<ol::modelInfoNeeds, menu::addresses::handlingList, menu::values::modelHandling>;

/* Where the axles are in the section with the wheels, and how much each one takes. */
struct HandlingAxles {
    static constexpr uintptr_t list = 0x1f8;
    static constexpr uintptr_t count = 0x200;
    static constexpr uintptr_t size = 0x34;
};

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

    static constexpr uintptr_t axlePlace = 0x8;
    struct Axle {
        uint32_t numbers[0xb];
    };

    static_assert(sharedPlace + offsetof(Shared, others) == 0xb4, "the first number after it that a slider changes");
    static_assert(sharedPlace + sizeof(Shared) == 0x1b8 && axlePlace + sizeof(Axle) == HandlingAxles::size,
                  "handling must match the game");

    static int32_t axlesIn(uintptr_t section);

    Shared shared_ = {};
    Axle axles_[mostAxles] = {};
    int32_t axleCount_ = 0;
};
