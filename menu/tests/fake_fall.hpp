#pragma once

#include "game.hpp"

#include "ol/ol.hpp"

/* What the game keeps about a fall of the player. */
class FakeFall {
  public:
    static void from(float height) {
        constexpr uint32_t fallEvent = 0x45757894;
        constexpr uint32_t removed = 4;
        listeners[0] = {.event = 0x1234, .owner = at(movement)};
        listeners[1] = {.event = fallEvent, .flags = removed, .owner = at(movement)};
        listeners[2] = {.event = fallEvent, .owner = at(fall)};
        in<uint32_t>(events, 0x44) = 3;
        in<uintptr_t>(events, 0x48) = at(listeners);
        in<uintptr_t>(fall, 0x10) = at(behaviour);
        in<uintptr_t>(behaviour, 0x20) = at(&shared);
        distance() = 20.0F;
        start() = landingStart() = shownStart() = height;
        ol::test::put(menu::addresses::pedEvents, +[](uint32_t /*number*/) { return at(events); });
        ol::test::put(menu::addresses::pedMovement, +[](uint32_t /*number*/) { return at(movement); });
        ol::test::put(
            menu::addresses::landingOf,
            +[](uintptr_t data) { return data == at(&shared) ? at(landing) : uintptr_t{0}; });
    }

    /* Heights, from which it goes down. */
    static float &start() { return in<float>(fall, 0xa0); }
    static float &landingStart() { return in<float>(landing, 0x24); }
    static float &shownStart() { return in<float>(movement, 0x6d28); }
    static float &distance() { return in<float>(fall, 0xa4); }

  private:
    struct Listener {
        uint32_t event;
        uint32_t flags;
        uintptr_t owner;
        uintptr_t function;
    };

    template <typename T> static T &in(uint8_t *data, uintptr_t field) { return *reinterpret_cast<T *>(data + field); }

    static uintptr_t at(void *data) { return reinterpret_cast<uintptr_t>(data); }

    inline static Listener listeners[3];
    alignas(uintptr_t) inline static uint8_t events[0x50];
    alignas(uintptr_t) inline static uint8_t fall[0xd8];
    alignas(uintptr_t) inline static uint8_t behaviour[0x28];
    alignas(uintptr_t) inline static uint8_t landing[0x28];
    alignas(uintptr_t) inline static uint8_t movement[0x6d30];
    inline static int shared;
};
