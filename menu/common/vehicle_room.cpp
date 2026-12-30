#include "common/vehicle_room.hpp"

using namespace ol;

namespace {

constexpr float overTheKerb = 0.7F; /* metres */

/* How far a vehicle may move, along and across the road. */
struct Shift {
    float ahead;
    float aside; /* to the right */
};

bool isClear(const Vec3 &from, const Vec3 &to, const Entity &ignored) {
    RayEnd wall;
    return !castRay(from, to, RayKind::Solid, ignored, wall) || !wall.hit;
}

bool isWayClear(const VehiclePose &from, const VehiclePose &to, const Entity &ignored) {
    return isClear(from.ground + (from.up() * overTheKerb), to.ground + (to.up() * overTheKerb), ignored);
}

/* All around in one height, from the middle. */
bool isClearAround(const Vec3 &middle, const Vec3 &along, const Vec3 &across, const Entity &ignored) {
    const Vec3 back = along * -1.0F;
    const Vec3 left = across * -1.0F;
    const Vec3 ends[] = {
        along, back, across, left, along + across, along + left, back + across, back + left,
    };
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Vec3 &end : ends) {
        if (!isClear(middle, middle + end, ignored)) {
            return false;
        }
    }
    return isClear(middle + across + back, middle + across + along, ignored) &&
           isClear(middle + left + back, middle + left + along, ignored);
}

/* So that it does not hang over the edge of a bridge. */
bool hasGroundBelow(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored) {
    const Vec3 along = pose.forward * size.halfLength();
    const Vec3 across = pose.right * size.halfWidth();
    Vec3 ground;
    return findGround(pose.ground + along + across, ignored, ground) &&
           findGround(pose.ground + along - across, ignored, ground) &&
           findGround(pose.ground - along + across, ignored, ground) &&
           findGround(pose.ground - along - across, ignored, ground);
}

/* A place next to where a vehicle is now. */
bool fitsBeside(const VehiclePose &from, const Vec3 &way, const VehicleSize &size, bool onGround, const Entity &ignored,
                VehiclePose &found) {
    VehiclePose pose = from.movedBy(way);
    if (!isWayClear(from, pose, ignored) || (onGround && !findGround(pose.ground, ignored, pose.ground)) ||
        (onGround && !hasGroundBelow(pose, size, ignored)) || !hasRoom(pose, size, ignored)) {
        return false;
    }
    found = pose;
    return true;
}

float moreOf(float now, float before) {
    return now > before ? now - before : 0.0F;
}

float positive(float number) {
    return number < 0.0F ? -number : number;
}

/* From its middle to its farthest corner in a direction along the ground. */
float reachAlong(const Vec3 &way, const VehiclePose &pose, const VehicleSize &size) {
    return (positive(way.dot(pose.forward)) * size.halfLength()) + (positive(way.dot(pose.right)) * size.halfWidth());
}

} // namespace

/* --- Pose and size --------------------------------------------------------------------------- */

Vec3 VehiclePose::up() const {
    return {
        .x = (right.y * forward.z) - (right.z * forward.y),
        .y = (right.z * forward.x) - (right.x * forward.z),
        .z = (right.x * forward.y) - (right.y * forward.x),
    };
}

VehiclePose VehiclePose::movedBy(const Vec3 &way) const {
    return {.ground = ground + way, .forward = forward, .right = right};
}

VehicleSize::VehicleSize(const Vehicle &vehicle) {
    const Bounds bounds = propBounds(vehicle);
    if (!bounds) {
        return;
    }
    halfLength_ = (bounds.max.y - bounds.min.y) * 0.5F;
    halfWidth_ = (bounds.max.x - bounds.min.x) * 0.5F;
    height_ = bounds.max.z - bounds.min.z;
    bottom_ = {
        .x = (bounds.min.x + bounds.max.x) * 0.5F,
        .y = (bounds.min.y + bounds.max.y) * 0.5F,
        .z = bounds.min.z,
    };
}

Vec3 VehicleSize::toBottom(const VehiclePose &pose) const {
    return (pose.right * bottom_.x) + (pose.forward * bottom_.y) + (pose.up() * bottom_.z);
}

VehiclePose VehicleSize::poseOf(const Vehicle &vehicle) const {
    const VehiclePose pose = {.ground = vehicle.position(), .forward = vehicle.forward(), .right = vehicle.right()};
    return pose.movedBy(toBottom(pose));
}

Vec3 VehicleSize::positionIn(const VehiclePose &pose) const {
    return pose.ground - toBottom(pose);
}

/* --- Room ------------------------------------------------------------------------------------ */

bool findGround(const Vec3 &place, const Entity &ignored, Vec3 &ground) {
    constexpr Vec3 above = {.z = 1.5F};
    constexpr Vec3 below = {.z = 0.8F};
    RayEnd found;
    if (!castRay(place + above, place - below, RayKind::World, ignored, found) || !found.hit) {
        return false;
    }
    ground = found.position;
    return true;
}

bool hasRoom(const VehiclePose &pose, const VehicleSize &size, const Entity &ignored) {
    const Vec3 up = pose.up();
    const Vec3 along = pose.forward * size.halfLength();
    const Vec3 across = pose.right * size.halfWidth();
    const Vec3 low = pose.ground + (up * overTheKerb);
    const Vec3 roof = pose.ground + (up * (size.height() > overTheKerb ? size.height() : overTheKerb));
    return isClear(low, roof, ignored) && isClearAround(low, along, across, ignored) &&
           isClearAround(roof, along, across, ignored);
}

bool findRoomInPlaceOf(const Vehicle &old, const VehicleSize &oldSize, const VehicleSize &size, bool onGround,
                       VehiclePose &pose) {
    constexpr Shift shifts[] = {
        {.ahead = 0.0F, .aside = 1.0F},  {.ahead = 0.0F, .aside = -1.0F}, {.ahead = 1.0F, .aside = 0.0F},
        {.ahead = -1.0F, .aside = 0.0F}, {.ahead = 1.0F, .aside = 1.0F},  {.ahead = 1.0F, .aside = -1.0F},
        {.ahead = 0.0F, .aside = 2.0F},  {.ahead = 0.0F, .aside = -2.0F},
    };
    const Vec3 ahead = pose.forward * (1.0F + moreOf(size.halfLength(), oldSize.halfLength()));
    const Vec3 aside = pose.right * (0.4F + moreOf(size.halfWidth(), oldSize.halfWidth()));
    const bool isSmaller = size.halfLength() <= oldSize.halfLength() && size.halfWidth() <= oldSize.halfWidth() &&
                           size.height() <= oldSize.height();
    if (isSmaller || hasRoom(pose, size, old)) {
        return true;
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Shift &shift : shifts) {
        if (fitsBeside(pose, (ahead * shift.ahead) + (aside * shift.aside), size, onGround, old, pose)) {
            return true;
        }
    }
    return false;
}

bool findRoomBehind(const Vehicle &vehicle, const VehiclePose &ahead, const VehicleSize &aheadSize,
                    const VehicleSize &size, bool onGround, VehiclePose &pose) {
    constexpr float gaps[] = {3.0F, 8.0F, 14.0F};
    constexpr float sides[] = {3.5F, 2.0F, 0.0F}; /* to the right */
    const float length = aheadSize.halfLength() + size.halfLength();
    for (const float gap : gaps) {
        for (const float side : sides) {
            const Vec3 way = (ahead.forward * -(length + gap)) + (ahead.right * side);
            if (fitsBeside(ahead, way, size, onGround, vehicle, pose)) {
                return true;
            }
        }
    }
    pose = ahead.movedBy(ahead.forward * -(length + gaps[0]));
    if (onGround) {
        findGround(pose.ground, vehicle, pose.ground);
    }
    return false;
}

/* --- Two vehicles ---------------------------------------------------------------------------- */

bool areWithin(float gap, const Vehicle &one, const Vehicle &other) {
    const VehicleSize size(one);
    const VehicleSize otherSize(other);
    if (!size || !otherSize) {
        return false;
    }
    const VehiclePose pose = size.poseOf(one);
    const VehiclePose otherPose = otherSize.poseOf(other);
    const Vec3 between = otherPose.ground - pose.ground;
    if (between.z > size.height() + gap || -between.z > otherSize.height() + gap) {
        return false;
    }
    const Vec3 ways[] = {pose.forward, pose.right, otherPose.forward, otherPose.right};
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Vec3 &direction : ways) {
        const Vec3 way = direction.horizontal().normalized();
        if (positive(way.dot(between)) > reachAlong(way, pose, size) + reachAlong(way, otherPose, otherSize) + gap) {
            return false;
        }
    }
    return true;
}
