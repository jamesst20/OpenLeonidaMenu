#include "common/vehicle_gap.hpp"

#include "ol/vehicle_room.hpp"

using namespace ol;

namespace {

float positive(float number) {
    return number < 0.0F ? -number : number;
}

/* From its middle to its farthest corner in a direction along the ground. */
float reachAlong(const Vec3 &way, const VehiclePose &pose, const VehicleSize &size) {
    return (positive(way.dot(pose.forward)) * size.halfLength()) + (positive(way.dot(pose.right)) * size.halfWidth());
}

} // namespace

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
