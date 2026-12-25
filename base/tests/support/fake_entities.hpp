#pragma once

#include "fake_natives.hpp"
#include "game.hpp"
#include "ol/nearby.hpp"

#include <cstring>

namespace ol::test {

/*
 * A few pretend people, vehicles or objects, in the game's list for their kind. Their handles count
 * from `firstHandle`.
 */
template <int32_t size> class FakeEntities {
  public:
    static constexpr uint64_t firstHandle = 0x100;

    static constexpr Handle handle(int32_t slot) { return {.lo = firstHandle + static_cast<uint64_t>(slot), .hi = 1}; }

    static Entity entity(int32_t slot) { return Entity(handle(slot)); }

    static uintptr_t object(int32_t slot) { return reinterpret_cast<uintptr_t>(objects_[slot]); }

    /* Writes a field of the one in a slot, which is then in use. */
    template <typename T> static void set(int32_t slot, size_t place, const T &value) {
        std::memcpy(objects_[slot] + place, &value, sizeof value);
        flags_[slot] = 0x1ffff;
    }

    /* Starts over with none, as the only entities in the game besides the player. */
    static void use(EntityKind kind) {
        std::memset(objects_, 0, sizeof objects_);
        std::memset(flags_, 0, sizeof flags_);
        for (uint8_t *object : objects_) {
            object[fake::presenceField] = 0x3;
        }
        for (const void *&list : lists_) {
            list = nullptr;
        }
        lists_[static_cast<int32_t>(kind)] = &pool_;
        put(addresses::entityLists, lists_);
        put(addresses::entityObject, find);
        put(addresses::entityHandle, handleOf);
        put(values::entityPresence, fake::presenceField);
    }

    /* Lists the same ones as another kind too. */
    static void listAs(EntityKind kind) { lists_[static_cast<int32_t>(kind)] = &pool_; }

  private:
    static constexpr size_t objectSize = 0x200;

    /* The game's list. */
    struct Pool {
        const void *items;
        uint32_t stride;
        uint32_t count;
        uint8_t unknown[0x10];
        const void *flags;
    };

    static uintptr_t find(const Handle *entity) {
        const uint64_t slot = entity->lo - firstHandle;
        return slot < static_cast<uint64_t>(size) ? object(static_cast<int32_t>(slot)) : fake::entityObject(entity);
    }

    static void handleOf(uintptr_t object, Handle *out, int32_t /*mode*/) {
        *out = handle(static_cast<int32_t>((object - reinterpret_cast<uintptr_t>(objects_)) / objectSize));
    }

    alignas(8) static inline uint8_t objects_[size][objectSize];
    static inline uint32_t flags_[size];
    static inline const Pool pool_ = {
        .items = objects_, .stride = objectSize, .count = size, .unknown = {}, .flags = flags_};
    static inline const void *lists_[5];
};

} // namespace ol::test
