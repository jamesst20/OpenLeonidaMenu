#pragma once

#include "common/game_marks.hpp"
#include "game.hpp"

#include <cstring>

/* A few pretend marks on the map. The number of a mark starts with its slot. */
class FakeMarks {
  public:
    static constexpr int32_t size = 16;

    static constexpr uint32_t number(int32_t slot) { return (static_cast<uint32_t>(slot) << 8U) | generation; }

    /* Starts over with none. */
    static void use() {
        std::memset(slots_, 0, sizeof slots_);
        std::memset(tags_, 0, sizeof tags_);
        followed = 0;
        ol::test::put(menu::addresses::mapMarks, &pointer_);
        ol::test::put(menu::addresses::mapMarkFollowed, &followed);
    }

    static void put(int32_t slot, uint32_t style, uint32_t name, const ol::Vec3 &position) {
        const uint32_t itsNumber = number(slot);
        set(slot, 0x88, style);
        set(slot, 0xd0, position.x);
        set(slot, 0xd4, position.y);
        set(slot, 0xd8, position.z);
        set(slot, 0x100, name);
        set(slot, 0x140, itsNumber);
        tags_[slot] = inUse | (generation << 24U);
    }

    static void remove(int32_t slot) { tags_[slot] = 0; }

    static inline uint32_t followed;

  private:
    static constexpr size_t slotSize = 0x150;
    static constexpr uint32_t inUse = 0xffffff;
    static constexpr uint32_t generation = 1;

    struct Pool {
        const void *slots;
        uint32_t stride;
        uint32_t size;
        uint8_t unknown[0x10];
        const void *tags;
        uint32_t inUse;
    };

    template <typename T> static void set(int32_t slot, size_t place, const T &value) {
        std::memcpy(slots_[slot] + place, &value, sizeof value);
    }

    alignas(8) static inline uint8_t slots_[size][slotSize];
    static inline uint32_t tags_[size];
    static inline const Pool pool_ = {
        .slots = slots_, .stride = slotSize, .size = size, .unknown = {}, .tags = tags_, .inUse = inUse};
    static inline const void *pointer_ = &pool_;
};
