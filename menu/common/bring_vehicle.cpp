#include "common/bring_vehicle.hpp"

#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

constexpr float halfLength = 3.0F; /* metres, of a large car */
constexpr float halfWidth = 1.4F;
constexpr Vec3 overTheKerb = {.z = 0.7F};

bool isClear(const Vec3 &from, const Vec3 &to, const Entity &ignored) {
    RayEnd wall;
    return !castRay(from, to, RayKind::Everything, ignored, wall) || !wall.hit;
}

/* Whether nothing stands in the place itself. */
bool hasRoomAt(const Vec3 &ground, const Vec3 &forward, const Vec3 &right, const Entity &ignored) {
    const Vec3 middle = ground + overTheKerb;
    const Vec3 along = forward * halfLength;
    const Vec3 across = right * halfWidth;
    return isClear(middle - along - across, middle + along + across, ignored) &&
           isClear(middle - along + across, middle + along - across, ignored) &&
           isClear(middle - along - across, middle + along - across, ignored) &&
           isClear(middle - along + across, middle + along + across, ignored);
}

} // namespace

bool findRoomForVehicle(const Player &player, const Entity &ignored, Vec3 &place) {
    constexpr float distances[] = {5.0F, 8.0F, 12.0F};
    const Vec3 start = player.position();
    const Vec3 forward = player.forward().horizontal();
    const Vec3 right = {.x = forward.y, .y = -forward.x};
    const Vec3 ways[] = {
        forward, right, right * -1.0F, forward + right, forward - right, forward * -1.0F,
    };
    const Vehicle own = player.vehicle();
    const Entity &around = own ? static_cast<const Entity &>(own) : player;
    for (const float distance : distances) {
        for (const Vec3 &way : ways) {
            const Vec3 ground = alongGround(start, way * distance);
            const bool isBehindWall = !isClear(start, ground + overTheKerb, around);
            if (!isBehindWall && hasRoomAt(ground, forward, right, ignored)) {
                place = ground;
                return true;
            }
        }
    }
    return false;
}

void bringVehicle(const Vehicle &vehicle) {
    constexpr Vec3 above = {.z = 1.0F};
    constexpr float standing = 0.7F; /* how much the roof points up */
    const Player player = Player::current();
    if (player.vehicle() == vehicle) {
        return;
    }
    Vec3 place;
    if (!findRoomForVehicle(player, vehicle, place)) {
        showProblem("There is no room for it here. Go to a more open place.");
        return;
    }
    const Vec3 forward = player.forward();
    natives::entitySetPosition.call(vehicle, place + above, headingOf(forward.x, forward.y), 0, 0, 0, 0);
    vehicle.setVelocity({});
    vehicle.setSpin(0.0F, 0.0F, 0.0F);
    vehicle.putOnGround();
    if (roofUp(vehicle) < standing) {
        putUpright(vehicle);
    }
}
