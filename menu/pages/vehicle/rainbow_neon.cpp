#include "vehicle/rainbow_neon.hpp"

#include "common/rainbow.hpp"

using namespace ol;

namespace rainbowNeon {

namespace {

constexpr uint32_t partFrames[] = {120, 60, 15};

uint8_t shade(uint32_t part) {
    constexpr float most = 255.0F;
    return static_cast<uint8_t>(rainbow(part, partFrames[speed - 1]) * most);
}

} // namespace

int32_t speed;
const char *const speedNames[] = {"Off", "Slow", "Normal", "Fast", nullptr};
static_assert(count(speedNames) == count(partFrames) + 2, "one name for each speed");

/* The game shows a light for one frame. */
void update(const Vehicle &vehicle) {
    constexpr float range = 3.0F; /* metres */
    constexpr float strength = 6.0F;
    constexpr float aboveWheels = 0.15F;
    constexpr float inwards = 0.8F; /* a part of the way to its edge */
    if (speed == 0 || !vehicle) {
        return;
    }
    const Bounds bounds = propBounds(vehicle);
    if (!bounds) {
        return;
    }
    const Vec3 side = vehicle.right() * (bounds.max.x * inwards);
    const Vec3 end = vehicle.forward() * (bounds.max.y * inwards);
    const Vec3 middle = vehicle.position() + Vec3{.z = bounds.min.z + aboveWheels};
    const Vec3 places[] = {middle + side, middle - side, middle + end, middle - end};
    for (const Vec3 &place : places) {
        menu::natives::light.call(place, shade(0), shade(1), shade(2), range, strength);
    }
}

} // namespace rainbowNeon
