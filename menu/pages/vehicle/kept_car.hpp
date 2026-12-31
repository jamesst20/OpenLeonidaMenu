#pragma once

#include "ol/ol.hpp"

/* Which vehicle in the world is the one of a saved slot, as numbers for the settings: a menu that starts again in the
 * running game then still knows it. */
class KeptCar {
  public:
    constexpr ol::List<uint32_t> numbers() { return numbers_; }

    /* The saved slot, or -1 while this is free. */
    [[nodiscard]] int32_t slot() const { return static_cast<int32_t>(numbers_[Slot]) - 1; }

    /* Whether the menu made or kept it, and can let go of it. One that a script of the game has is only watched. */
    [[nodiscard]] bool isOurs() const { return numbers_[IsOurs] != 0; }
    void setOurs() { numbers_[IsOurs] = 1; }

    /* The clock starts at 0 with the game, so what was kept later than now was kept in an earlier game. */
    [[nodiscard]] bool isFromEarlierGame() const { return numbers_[KeptAt] > seconds(); }

    /* Empty while it is not in the world. The game may use a handle again, but gives each vehicle its own number. */
    [[nodiscard]] ol::Vehicle vehicle() const {
        const ol::Vehicle vehicle(ol::Handle{.lo = pair(Handle), .hi = pair(Handle + 2)});
        const uintptr_t object = vehicle.object();
        return object != 0 && numberOf(object) == numbers_[Number] ? vehicle : ol::Vehicle();
    }

    void clear() {
        for (uint32_t &number : numbers_) {
            number = 0;
        }
    }

    void set(int32_t slot, const ol::Vehicle &vehicle, bool isOurs) {
        const ol::Handle &handle = vehicle.handle();
        numbers_[Slot] = static_cast<uint32_t>(slot + 1);
        numbers_[Handle] = static_cast<uint32_t>(handle.lo);
        numbers_[Handle + 1] = static_cast<uint32_t>(handle.lo >> 32U);
        numbers_[Handle + 2] = static_cast<uint32_t>(handle.hi);
        numbers_[Handle + 3] = static_cast<uint32_t>(handle.hi >> 32U);
        numbers_[Number] = numberOf(vehicle.object());
        numbers_[KeptAt] = seconds();
        numbers_[IsOurs] = isOurs ? 1 : 0;
    }

  private:
    enum Place : uint8_t { Slot = 0, Handle = 1, Number = 5, KeptAt = 6, IsOurs = 7, PlaceCount = 8 };

    static uint32_t seconds() { return static_cast<uint32_t>(ol::clockMicroseconds() / 1'000'000); }

    static uint32_t numberOf(uintptr_t object) {
        return ol::memory::read<uint32_t>(object + ol::values::entityId.get());
    }

    [[nodiscard]] uint64_t pair(int32_t place) const {
        return (uint64_t{numbers_[place + 1]} << 32U) | numbers_[place];
    }

    uint32_t numbers_[PlaceCount] = {};
};
