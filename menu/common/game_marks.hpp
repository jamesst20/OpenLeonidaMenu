#pragma once

#include "ol/ol.hpp"

/* A mark that the game has on the player's map. */
struct GameMark {
    uint32_t number = 0; /* the game's name for it; a later mark gets another one */
    uint32_t style = 0;  /* one of markStyles, or many others */
    uint32_t name = 0;   /* the key of its text, or 0 */
    ol::Vec3 position;

    explicit operator bool() const { return number != 0; }
};

namespace markStyles {

inline constexpr uint32_t objective = ol::textKeyOf("blip_style_objective");
inline constexpr uint32_t waypoint = ol::textKeyOf("blip_style_waypoint");
inline constexpr uint32_t personalVehicle = 0xd5287ecc; /* also the key of its name */

} // namespace markStyles

/* All marks at this moment: for (const GameMark &mark : GameMarks()) */
class GameMarks {
  public:
    GameMarks();

    /* The mark with this number, or an empty one when it is gone. */
    [[nodiscard]] GameMark find(uint32_t number) const;

    /* The one that the game leads the player to, or an empty one. It can be the waypoint. */
    [[nodiscard]] GameMark followed() const;

    /* Steps over the free slots. */
    class Iterator {
      public:
        Iterator(const GameMarks &marks, uint32_t slot) : marks_(marks), slot_(slot) { skipFree(); }

        const GameMark &operator*() const { return mark_; }
        bool operator!=(const Iterator &other) const { return slot_ != other.slot_; }

        Iterator &operator++() {
            slot_++;
            skipFree();
            return *this;
        }

      private:
        void skipFree() {
            while (slot_ < marks_.size_ && !(mark_ = marks_.at(slot_))) {
                slot_++;
            }
        }

        const GameMarks &marks_;
        uint32_t slot_;
        GameMark mark_;
    };

    [[nodiscard]] Iterator begin() const { return {*this, 0}; }
    [[nodiscard]] Iterator end() const { return {*this, size_}; }

  private:
    /* The mark in a slot, or an empty one when the slot is free. */
    [[nodiscard]] GameMark at(uint32_t slot) const;

    uintptr_t slots_ = 0;
    uintptr_t tags_ = 0; /* whether a slot is in use, and how often it was before */
    uint32_t stride_ = 0;
    uint32_t size_ = 0;
    uint32_t inUse_ = 0; /* the bits of a tag that are set then */
};
