#include "vehicle/plane_flight.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

Vehicle turning;
float turnSeconds;

void stopTurning() {
    turning.setSpin(0.0F, 0.0F, 0.0F);
    turning = {};
}

/* Rolls towards the side that is higher, and levels the nose. */
void turn() {
    constexpr float upright = 0.95F; /* how much the roof points up */
    constexpr float nearlyUpright = 0.5F;
    constexpr float longest = 2.5F;   /* seconds */
    constexpr float rollSpeed = 5.0F; /* radians per second */
    constexpr float steadySpeed = 2.0F;
    const float up = roofUp(turning);
    turnSeconds += frameSeconds();
    if (up > upright || turnSeconds > longest) {
        stopTurning();
        return;
    }
    const float speed = up > nearlyUpright ? steadySpeed : rollSpeed;
    turning.setSpin(-turning.forward().z * rollSpeed, turning.right().z >= 0.0F ? speed : -speed, 0.0F);
}

/* Turns a vehicle over that has been lying for a moment. */
void watch(const Vehicle &vehicle) {
    constexpr float tippedOver = 0.2F;
    constexpr float lyingSpeed = 1.5F; /* metres per second */
    constexpr float lyingSeconds = 1.5F;
    static float lying;
    if (roofUp(vehicle) > tippedOver || vehicle.velocity().horizontalLength() > lyingSpeed) {
        lying = 0.0F;
        return;
    }
    lying += frameSeconds();
    if (lying > lyingSeconds) {
        lying = 0.0F;
        putUpright(vehicle);
    }
}

void frame() {
    if (turning) {
        turn();
    } else if (autoFlip && !planeFlight::isFlying()) {
        if (const Vehicle vehicle = Player::current().vehicle()) {
            watch(vehicle);
        }
    }
}

const Setting settings[] = {
    {"auto_flip", autoFlip, false},
};

} // namespace

bool autoFlip;

float roofUp(const Vehicle &vehicle) {
    const Vec3 right = vehicle.right();
    const Vec3 forward = vehicle.forward();
    return (right.x * forward.y) - (right.y * forward.x);
}

/* The game has a call that puts a vehicle on its wheels, but it often does nothing for one that lies on its side. */
void putUpright(const Vehicle &vehicle) {
    constexpr float hopSpeed = 5.0F; /* metres per second */
    Vec3 velocity = vehicle.velocity();
    velocity.z = hopSpeed;
    vehicle.setVelocity(velocity);
    turning = vehicle;
    turnSeconds = 0.0F;
}

const Feature uprightFeature = {.settings = settings, .frame = frame};
