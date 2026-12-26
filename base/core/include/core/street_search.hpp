#pragma once

#include "ol/types.hpp"

namespace ol {

/* Finds the street next to a building. It looks at the ground from above, on lines that go out from the middle, and
 * adds up only the walls: a hill does not count, so it works on a slope too. The low places are the street. */
class StreetSearch {
  public:
    enum class State : uint8_t { Looking, AtMiddle, Beside, Nothing };

    void start(const Vec3 &middle, float height);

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

    Vec3 middle_;
    Vec3 spot_;
    Sample samples_[lines][steps];
    int32_t line_ = 0;
    int32_t step_ = 0;
    int32_t known_ = 0;
    float street_ = 0.0F; /* the walls down to it */
};

} // namespace ol
