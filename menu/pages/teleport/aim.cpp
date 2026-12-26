#include "teleport/aim.hpp"

using namespace ol;

namespace {

constexpr int32_t checkEvery = 12; /* frames, for the camera to follow */

/* From half a turn to one side to half a turn to the other. */
float signedAngle(float angle) {
    const float whole = withinTurn(angle);
    return whole > pi ? whole - fullTurn : whole;
}

float tiltOf(const Vec3 &way) {
    return signedAngle(headingOf(-way.z, way.horizontalLength()));
}

} // namespace

void Aim::start(const Vec3 &place) {
    place_ = place;
    frames_ = 0;
}

int8_t Aim::push(Axis &axis, float off, bool isCheck) {
    constexpr float close = 1.5F * degree;
    constexpr float worse = 2.0F * degree;
    constexpr float least = 42.0F; /* less than that does nothing in many games */
    constexpr float most = 105.0F;
    constexpr float perRadian = 200.0F;
    const float size = __builtin_fabsf(off);
    if (isCheck) {
        if (size > __builtin_fabsf(axis.before) + worse) {
            axis.isInverted = !axis.isInverted;
        }
        axis.before = off;
    }
    if (size < close) {
        return 0;
    }
    const float amount = clamp(size * perRadian, least, most);
    return static_cast<int8_t>((off > 0.0F) == axis.isInverted ? amount : -amount);
}

bool Aim::update(float higher) {
    constexpr float middle = 3.0F * degree;
    const Vec3 way = place_ - cameraPosition();
    const Vec3 look = cameraForward();
    const float turn = signedAngle(headingOf(way.x, way.y) - headingOf(look.x, look.y)); /* to the left */
    const float tilt = tiltOf(way) + higher - tiltOf(look);                              /* up */
    const bool isFirst = frames_ == 0;
    if (isFirst) {
        turn_.before = turn;
        tilt_.before = tilt;
    }
    const bool isCheck = !isFirst && frames_ % checkEvery == 0;
    frames_++;
    pretendRightStick({.x = push(turn_, turn, isCheck), .y = push(tilt_, tilt, isCheck)});
    const float larger = __builtin_fabsf(turn) > __builtin_fabsf(tilt) ? turn : tilt;
    off_ = static_cast<int32_t>(__builtin_fabsf(larger) / degree);
    return __builtin_fabsf(turn) < middle && __builtin_fabsf(tilt) < middle;
}
