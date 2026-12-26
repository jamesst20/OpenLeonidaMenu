#pragma once

#include "ol/ol.hpp"

/* Turns the camera to a place with the right stick, as a player would. It looks at what the camera does, so it also
 * works with inverted sticks and in the phone's camera, whatever its speed is. */
class Aim {
  public:
    static constexpr auto needs = ol::listOf<ol::natives::cameraPosition, ol::addresses::cameraForward>;

    void start(const ol::Vec3 &place);

    /* Call it in every frame. `higher` is an angle to look above the place. Returns whether it is in the middle. */
    bool update(float higher);

    /* How far the middle of the picture is from the place, in degrees, as of the last update. */
    [[nodiscard]] int32_t degreesOff() const { return off_; }

  private:
    struct Axis {
        float before = 0.0F; /* how far it was off some frames ago */
        bool isInverted = false;
    };

    static int8_t push(Axis &axis, float off, bool isCheck);

    ol::Vec3 place_;
    Axis turn_;
    Axis tilt_;
    int32_t frames_ = 0;
    int32_t off_ = 0;
};
