#include "vehicle/plane_flight.hpp"

#include "vehicle/flight_model.hpp"

using namespace ol;

namespace planeFlight {

namespace {

constinit flight::Flight current;
Vehicle flown;

bool canFly(const Vehicle &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    if (!info) {
        return false;
    }
    switch (info->kind) {
    case VehicleKind::Plane:
    case VehicleKind::Helicopter:
    case VehicleKind::Train:
    case VehicleKind::Trailer:
        return false;
    default:
        return true;
    }
}

bool isPilot(const Player &player) {
    return player.isAlive() && menu::natives::pedSeat.call<int32_t>(player) == seats::driver &&
           !Player::isTeleporting();
}

/* From -1 to 1. Finer near the middle, and worn sticks do nothing. */
float fromStick(int8_t place) {
    constexpr float deadZone = 0.12F;
    constexpr float most = 127.0F;
    const float way = clamp(static_cast<float>(place) / most, -1.0F, 1.0F);
    const float size = (__builtin_fabsf(way) - deadZone) / (1.0F - deadZone);
    if (size <= 0.0F) {
        return 0.0F;
    }
    return way > 0.0F ? size * size : -size * size;
}

flight::Controls readControls() {
    const Input &input = padInput();
    const float left = input.isHeld(buttons::l1) ? 1.0F : 0.0F;
    const float right = input.isHeld(buttons::r1) ? 1.0F : 0.0F;
    return {
        .pitch = fromStick(input.leftStick.y),
        .roll = fromStick(input.leftStick.x),
        .yaw = left - right,
        .throttle = input.isHeld(buttons::r2),
        .brake = input.isHeld(buttons::l2),
    };
}

/* Where the world is not loaded, a flying vehicle is high up, and any other one waits. A bridge may count for only one
 * of the two ways to measure, and the water for the other. */
float heightOf(const Vehicle &vehicle) {
    constexpr float highUp = 1000.0F;
    const Vec3 position = vehicle.position();
    float surface = 0.0F;
    if (!surfaceBelow(position, surface)) {
        return current.isFlying() ? highUp : 0.0F;
    }
    const float overSurface = position.z - surface;
    const float overGround = vehicle.height();
    return overGround > 0.0F && overGround < overSurface ? overGround : overSurface;
}

} // namespace

bool update(const Vehicle &vehicle, float topSpeed) {
    if (vehicle != flown) {
        end();
        flown = vehicle;
    }
    if (!canFly(vehicle) || !isPilot(Player::current())) {
        current.end();
        return false;
    }
    const flight::Body body = {
        .velocity = vehicle.velocity(),
        .attitude = {.forward = vehicle.forward(), .right = vehicle.right()},
        .height = heightOf(vehicle),
    };
    flight::Motion motion;
    if (!current.update(body, readControls(), flight::speedsFor(topSpeed), frameSeconds(), motion)) {
        return false;
    }
    hideButtons(buttons::l1 | buttons::r1);
    vehicle.setVelocity(motion.velocity);
    vehicle.setSpin(motion.spin.pitch, motion.spin.roll, motion.spin.yaw);
    return true;
}

void end() {
    current.end();
    flown = {};
}

bool isFlying() {
    return current.isFlying();
}

} // namespace planeFlight
