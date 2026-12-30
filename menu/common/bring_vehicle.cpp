#include "common/bring_vehicle.hpp"

using namespace ol;

void bringVehicle(const Vehicle &vehicle) {
    constexpr float distance = 5.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    if (player.vehicle() == vehicle) {
        return;
    }
    const VehicleSize size(vehicle);
    const Vec3 forward = player.forward();
    const Vec3 wish = alongGround(player.position(), forward.horizontal() * distance) + above;
    VehiclePose pose;
    if (!findRoomNear(wish, forward, player.position(), size, vehicle, pose)) {
        showProblem("There is no room for it here. Go to a more open place.");
        return;
    }
    const Vec3 &front = pose.forward;
    natives::entitySetPosition.call(vehicle, size.positionIn(pose) + above, headingOf(front.x, front.y), 0, 0, 0, 0);
    vehicle.setVelocity({});
    vehicle.setSpin(0.0F, 0.0F, 0.0F);
    putVehicle(vehicle, size, pose, true);
}
