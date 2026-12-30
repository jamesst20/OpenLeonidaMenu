#include "bodyguard/convoy_places.hpp"

#include "common/fixed_list.hpp"

using namespace ol;

namespace {

constexpr float carLength = 6.0F; /* metres */

float lengthOf(VehicleModel model) {
    return carLength + convoyPlaces::extraLength(model);
}

struct Obstacle {
    Vec3 position;
    float length = 0.0F;
};

FixedList<Obstacle, 256> traffic;

/* Once for trying many places. The player's own vehicle is not one of them. */
void lookAround() {
    constexpr float radius = 250.0F; /* metres */
    traffic.clear();
    eachObjectNear(EntityKind::Vehicle, radius, [](uintptr_t object) {
        traffic.add({
            .position = objectPosition(object),
            .length = lengthOf(static_cast<VehicleModel>(modelOf(object))),
        });
    });
}

/* Whether no vehicle that was there then is in the way of one of this length. */
bool isFree(const Vec3 &place, float length) {
    constexpr float gap = 1.0F; /* metres */
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Obstacle &vehicle : traffic) {
        if (vehicle.position.distance(place) < ((vehicle.length + length) * 0.5F) + gap) {
            return false;
        }
    }
    return true;
}

/* Whether nothing stands between the vehicle and a place for another one. */
bool isOpen(const Vehicle &vehicle, const Vec3 &place, const Vec3 &way, float halfLength) {
    constexpr float halfWidth = 1.6F; /* metres, of a large car */
    constexpr Vec3 overTheKerb = {.z = 0.6F};
    const Vec3 from = vehicle.position() + overTheKerb;
    const Vec3 end = place + overTheKerb + (way * halfLength);
    const Vec3 side = {.x = -way.y * halfWidth, .y = way.x * halfWidth};
    const Vec3 corners[] = {end, end + side, end - side};
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Vec3 &corner : corners) {
        RayEnd wall;
        if (castRay(from, corner, RayKind::Solid, vehicle, wall) && wall.hit) {
            return false;
        }
    }
    return true;
}

} // namespace

namespace convoyPlaces {

float extraLength(VehicleModel model) {
    constexpr float ofTruck = 7.0F; /* metres */
    const VehicleInfo *const info = infoOf(model);
    return info && info->kind >= VehicleKind::Truck && info->kind <= VehicleKind::Military ? ofTruck : 0.0F;
}

bool isInView(const Vec3 &place) {
    constexpr float farthest = 200.0F; /* metres */
    constexpr float halfAngle = 0.6F;  /* its cosine: a bit more than the picture shows */
    const Vec3 way = place - cameraPosition();
    return way.length() < farthest && way.normalized().dot(cameraForward()) > halfAngle;
}

const Trail::Point *onRoad(const Trail &trail, const Vec3 &player, float distance, VehicleModel model) {
    lookAround();
    const float length = lengthOf(model);
    return trail.behind(player, distance, [length](const Vec3 &place) { return isFree(place, length); });
}

bool near(const Vehicle &other, VehicleModel model, Trail::Point &place) {
    constexpr float gap = 6.0F;         /* metres */
    constexpr Vec3 above = {.z = 1.0F}; /* a slope would otherwise hide a part of it */
    lookAround();
    const float length = lengthOf(model);
    const float distance = ((lengthOf(static_cast<VehicleModel>(other.model())) + length) * 0.5F) + gap;
    const Vec3 forward = other.forward().horizontal();
    const Vec3 right = other.right().horizontal();
    const Vec3 ways[] = {forward * -1.0F, right * -1.0F, right};
    for (const Vec3 &way : ways) {
        const Vec3 position = alongGround(other.position(), way * distance);
        if (isFree(position, length) && isOpen(other, position, way, length * 0.5F)) {
            place = {.position = position + above, .forward = forward};
            return true;
        }
    }
    return false;
}

} // namespace convoyPlaces
