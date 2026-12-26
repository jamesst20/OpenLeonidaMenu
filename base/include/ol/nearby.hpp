#pragma once

#include "ol/entity.hpp"

/* Everything that is in the world right now. */

namespace ol {

inline constexpr int32_t mostVehicles = 1024;

/* The game's objects of one kind: for (const uintptr_t object : EntityList(EntityKind::Vehicle)) */
class EntityList {
  public:
    explicit EntityList(EntityKind kind);

    /* Slots, which may be free. 0 when there is no list. */
    [[nodiscard]] uint32_t size() const { return size_; }

    /* The object in a slot, or 0 when the slot is free. */
    [[nodiscard]] uintptr_t at(uint32_t slot) const;

    /* Steps over the free slots. */
    class Iterator {
      public:
        Iterator(const EntityList &list, uint32_t slot) : list_(list), slot_(slot) { skipFree(); }

        uintptr_t operator*() const { return list_.at(slot_); }
        bool operator!=(const Iterator &other) const { return slot_ != other.slot_; }

        Iterator &operator++() {
            slot_++;
            skipFree();
            return *this;
        }

      private:
        void skipFree() {
            while (slot_ < list_.size() && list_.at(slot_) == 0) {
                slot_++;
            }
        }

        const EntityList &list_;
        uint32_t slot_;
    };

    [[nodiscard]] Iterator begin() const { return {*this, 0}; }
    [[nodiscard]] Iterator end() const { return {*this, size_}; }

  private:
    uintptr_t items_ = 0;
    uintptr_t flags_ = 0;
    uint32_t stride_ = 0;
    uint32_t size_ = 0;
};

/* Like Entity::position, but much faster for going through a list. */
Vec3 objectPosition(uintptr_t object);

/* The model an object was made from, or 0. */
uint64_t modelOf(uintptr_t object);

/*
 * Whether something of the map, like a chair of a café, was removed. The game keeps it in its list, to put it back
 * when the player returns.
 */
bool isRemoved(uintptr_t object);

/* Whether a mission made it. */
bool isFromMission(uintptr_t object);

/* Takes it out of the world. Returns false for the player and the vehicle they are in. */
bool removeObject(uintptr_t object);

/*
 * Calls `visit` for each one within some metres of the player, without the player and their vehicle. The game has room
 * for fewer than 2000 handles, shares them with its own scripts and keeps them for as long as the entity is there. An
 * area can have more objects than that, so use this for them, and Entity::of for the few that turn out to matter.
 */
void eachObjectNear(EntityKind kind, float radius, void (*visit)(uintptr_t object));

/* The same with handles, for vehicles and people. */
void eachNear(EntityKind kind, float radius, void (*visit)(const Entity &entity));

/* What an item that uses eachNear needs. */
inline constexpr auto nearbyNeeds = listOf<addresses::entityLists, addresses::entityObject, addresses::entityHandle>;

} // namespace ol
