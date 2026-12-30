#pragma once

#include "common/fixed_list.hpp"
#include "ol/ol.hpp"

/* A room of a building. The corners count from the middle of the building, without its turn. */
struct Room {
    ol::Vec3 low;
    ol::Vec3 high;

    [[nodiscard]] constexpr float area() const { return (high.x - low.x) * (high.y - low.y); }
};

/* What the game keeps about the inside of a building. */
class Building {
  public:
    Building() = default;

    /* Empty when there is none at this place. */
    static Building at(const ol::Vec3 &place);

    explicit operator bool() const { return number_ != 0; }

    [[nodiscard]] bool isLoaded() const;

    /* The largest rooms, the largest one first. None while it is not loaded. */
    static constexpr int32_t mostRooms = 4;
    [[nodiscard]] FixedList<Room, mostRooms> largestRooms() const;

    /* From a place in one of its rooms to the same place in the world. */
    [[nodiscard]] ol::Vec3 toWorld(const ol::Vec3 &inside) const;

  private:
    int32_t number_ = 0;   /* what the game's natives want */
    ol::Vec3 place_;       /* its middle, on the ground floor */
    ol::Vec3 turn_;        /* as a quaternion */
    uintptr_t loaded_ = 0; /* what was loaded for it, or 0 */
};

/* Takes the player into a building. The place to stand is searched for when its rooms are there. */
class BuildingVisit {
  public:
    /* Returns false when the player is on the way somewhere else. */
    bool start(const ol::Vec3 &place);
    void update();
    void reset() { isRunning_ = false; }

    /* Lets the player go where they are. */
    void cancel();

    [[nodiscard]] bool isRunning() const { return isRunning_; }

    static constexpr auto needs = ol::listOf<ol::Player::teleportNeeds, ol::rayNeeds, menu::natives::interiorAt,
                                             menu::natives::interiorReady, menu::addresses::interiors>;

  private:
    /* The first search only takes the bare floor under a ceiling. The second one takes whatever carries the player,
     * which is all that a cave has. */
    enum class Search : uint8_t { BareFloor, Anything };

    bool tryNext(const Building &building);
    bool findSpot(const Building &building, const Room &room, float x, float y, Search search);
    void finish(const ol::Vec3 &target);
    void put(const ol::Vec3 &place) const;

    bool isRunning_ = false;
    uint32_t started_ = 0; /* frames */
    uint32_t settled_ = 0; /* frames since the building was loaded */
    int32_t tried_ = 0;
    ol::Player player_;
    ol::Vec3 origin_;
    ol::Vec3 place_;
    ol::Vec3 spot_;
};
