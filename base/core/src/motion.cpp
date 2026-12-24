#include "ol/motion.hpp"

namespace ol {

// NOLINTNEXTLINE(misc-const-correctness): the native writes the height
bool surfaceBelow(const Vec3 &position, float &height) {
    return natives::surfaceHeight.call<bool>(position, 1, &height);
}

Vec3 alongGround(const Vec3 &from, const Vec3 &way) {
    constexpr float nearGround = 5.0F; /* metres */
    constexpr float climb = 1.0F;      /* the most in one step, so that a ceiling does not count as the ground */
    constexpr int32_t steps = 8;
    float ground = 0.0F;
    if (!surfaceBelow(from, ground) || from.z - ground > nearGround) {
        return from + way;
    }
    Vec3 place = {.x = from.x, .y = from.y, .z = ground};
    for (int32_t i = 0; i < steps; i++) {
        place += way.horizontal() * (1.0F / static_cast<float>(steps));
        if (surfaceBelow(place + Vec3{.z = climb}, ground) && place.z - ground < nearGround) {
            place.z = ground;
        }
    }
    return place;
}

} // namespace ol
