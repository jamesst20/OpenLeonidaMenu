#include "common/open_place.hpp"

using namespace ol;

namespace {

constexpr Vec3 toTheEyes = {.z = 0.6F}; /* and over most of what stands around */

/* A person appears with the middle a metre above the ground. The player's own height does not tell where that is: they
 * may be a dog, or stand on a slope. */
Vec3 onTheGround(const Player &player, const Vec3 &place) {
    constexpr Vec3 up = {.z = 1.0F};
    constexpr Vec3 down = {.z = -4.0F};
    RayEnd ground;
    if (!castRay(place + up, place + down, RayKind::World, player, ground) || !ground.hit) {
        return place;
    }
    return ground.position + up;
}

} // namespace

Vec3 openPlaceAround(const Player &player, float nearest, float farthest) {
    constexpr int32_t mostTries = 12;
    const Vec3 from = player.position();
    Vec3 place;
    for (int32_t i = 0; i < mostTries; i++) {
        place = randomAround(from, nearest, farthest);
        RayEnd wall;
        if (!castRay(from + toTheEyes, place + toTheEyes, RayKind::Solid, player, wall) || !wall.hit) {
            break;
        }
    }
    return onTheGround(player, place);
}

Vec3 openPlaceAlong(const Player &player, const Vec3 &way) {
    constexpr float body = 0.6F; /* metres that somebody needs */
    constexpr float tooClose = 1.2F;
    constexpr float farthest = 3.0F;
    const Vec3 from = player.position();
    const float length = way.length();
    RayEnd wall;
    if (!castRay(from + toTheEyes, from + toTheEyes + way, RayKind::Solid, player, wall) || !wall.hit) {
        return onTheGround(player, from + way);
    }
    const float free = clamp(wall.position.distance(from + toTheEyes) - body, 0.0F, length);
    if (free < tooClose) {
        return openPlaceAround(player, tooClose, farthest);
    }
    return onTheGround(player, from + (way * (free / length)));
}
