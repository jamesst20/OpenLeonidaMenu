#pragma once

#include "ol/player.hpp"
#include "ol/types.hpp"

namespace ol {

/* Finds the street next to a building. It looks at the ground from above, on lines that go out from the middle, and
 * adds up only the walls: a hill does not count, so it works on a slope too. The low places are the street. */
class StreetSearch {
  public:
    enum class State : uint8_t { Looking, AtMiddle, Beside, Nothing };

    /* `from` is how high it looks from: over everything, or with `isOnFloor` just over
     * the floor of the middle, and then it stays there and does not look for a street. `clearance` is the least way to a wall. With
     * `needsView`, a spot in the middle itself is not good enough. */
    void start(const Vec3 &middle, float height, float from, float clearance, bool needsView, bool isOnFloor, bool isSmall);

    /* Looks at a few places. Call it once per frame until it is not Looking any more. */
    State update();

    /* On the ground, once it is Beside. */
    [[nodiscard]] const Vec3 &spot() const { return spot_; }

    /* For the log: how far down the street is, and how many places were loaded. */
    [[nodiscard]] float drop() const { return -street_; }
    [[nodiscard]] int32_t known() const { return known_; }

  private:
    static constexpr int32_t lines = 16;
    static constexpr int32_t steps = 40; /* on each line */

    struct Sample {
        float height = 0.0F;
        float walls = 0.0F; /* up and down from the middle, without the slopes */
        bool isKnown = false;
    };

    static Vec3 placeOf(const Vec3 &middle, int32_t line, int32_t step);
    void look();
    void findStreet();
    [[nodiscard]] bool isStreet(const Sample &sample) const;
    [[nodiscard]] int32_t firstOn(int32_t line, float clearance) const;
    bool choose(float clearance);
    State finish();
    State findView();
    State findShallowView(int32_t round);
    State findNear();
    [[nodiscard]] bool sees(const Vec3 &place) const;

    Vec3 middle_;
    Vec3 spot_;
    Sample samples_[lines][steps];
    int32_t line_ = 0;
    int32_t step_ = 0;
    int32_t known_ = 0;
    float street_ = 0.0F; /* the walls down to it */
    float from_ = 0.0F;
    float clearance_ = 0.0F;
    bool needsView_ = false;
    bool isOnFloor_ = false;
    bool isSmall_ = false; /* not a building, so what is below a cliff is not its street */
    bool isFar_ = false;   /* the street is, so it looks for something nearer */
    Vec3 farSpot_;
    int32_t round_ = 0; /* of looking for a view */
    bool isFound_ = false; /* a spot in shallow water, so far */
};

/* The floors below a roof or a bridge, from the top. */
class FloorList {
  public:
    /* Needs the surface that is seen from above, and how far down to look. */
    void find(const Vec3 &place, float surface, float lowest);

    /* Returns false when there is no such floor. */
    bool choose(Floor floor, float street, float &height) const;

  private:
    static constexpr int32_t most = 24;
    float heights_[most] = {};
    int32_t count_ = 0;
};

} // namespace ol
