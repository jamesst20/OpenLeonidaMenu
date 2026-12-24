#include "common/open_place.hpp"

using namespace ol;

Vec3 openPlaceAround(const Player &player, float nearest, float farthest) {
    constexpr int32_t mostTries = 12;
    constexpr Vec3 toTheEyes = {.z = 0.6F}; /* and over most of what stands around */
    const Vec3 from = player.position();
    Vec3 place;
    for (int32_t i = 0; i < mostTries; i++) {
        place = randomAround(from, nearest, farthest);
        RayEnd wall;
        if (!castRay(from + toTheEyes, place + toTheEyes, RayKind::Solid, player, wall) || !wall.hit) {
            break;
        }
    }
    return place;
}
