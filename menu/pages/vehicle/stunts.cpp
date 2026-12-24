#include "vehicle/stunts.hpp"

#include "vehicle/vehicle.hpp"

using namespace ol;

namespace stunts {

namespace {

/* Each one lands after one turn. */
struct Trick {
    float up = 0.0F; /* metres per second */
    float ahead = 0.0F;
    float pitch = 0.0F; /* radians per second */
    float roll = 0.0F;
    float yaw = 0.0F;
};

constexpr Trick tricks[] = {
    {.up = 7.0F, .roll = 4.4F}, {.up = 8.0F, .pitch = 3.9F},  {.up = 5.0F},
    {.up = 5.0F, .yaw = 6.2F},  {.up = 8.0F, .ahead = 25.0F}, {.up = 8.0F, .pitch = -3.9F},
};

constexpr float speedLimits[] = {0.0F, 30.0F, 50.0F, 80.0F, 120.0F}; /* km/h */

constexpr int32_t wheelie = 1;
constexpr int32_t stoppie = 2;
constexpr int32_t twoWheels = 3;
constexpr float tilt = 0.5F; /* how far the nose or the side points up at most: 30 degrees */
constexpr float balanceSpeed = 1.5F;

/* The nearer it gets to the angle, the slower it rolls. It rolls back when it leans further. */
void keepOnTwoWheels(const Vehicle &vehicle) {
    constexpr float gain = 5.0F;
    if (roofUp(vehicle) <= 0.0F) {
        return;
    }
    const float speed = (tilt - vehicle.right().z) * gain;
    vehicle.setSpin(0.0F, speed < balanceSpeed ? -speed : -balanceSpeed, 0.0F);
}

void keepBalance(const Vehicle &vehicle) {
    const float nose = vehicle.forward().z;
    if (balance == wheelie && nose < tilt) {
        vehicle.setSpin(balanceSpeed, 0.0F, 0.0F);
    } else if (balance == stoppie && nose > -tilt) {
        vehicle.setSpin(-balanceSpeed, 0.0F, 0.0F);
    } else if (balance == twoWheels) {
        keepOnTwoWheels(vehicle);
    }
}

void limitSpeed(const Vehicle &vehicle) {
    Vec3 velocity = vehicle.velocity();
    const float speed = velocity.horizontalLength() * kmh;
    const float most = speedLimits[speedLimit];
    if (speed > most) {
        velocity.x *= most / speed;
        velocity.y *= most / speed;
        vehicle.setVelocity(velocity);
    }
}

} // namespace

bool instantStop;
bool spin;

int32_t trick;
const char *const trickNames[] = {
    "Kickflip", "Backflip", "Bunny hop", "360 spin", "Launch", "Front flip", nullptr,
};
static_assert(count(trickNames) == count(tricks) + 1, "one name for each trick");

int32_t speedLimit;
const char *const speedLimitNames[] = {"Off", "30 km/h", "50 km/h", "80 km/h", "120 km/h", nullptr};
static_assert(count(speedLimitNames) == count(speedLimits) + 1, "one name for each limit");

int32_t balance;
const char *const balanceNames[] = {"Off", "Wheelie", "Stoppie", "Two wheels L", nullptr};

void runTrick() {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        showHelp("Get in a vehicle first.");
        return;
    }
    doTrick(vehicle, trick);
}

void doTrick(const Vehicle &vehicle, int32_t number) {
    const Trick &chosen = tricks[number];
    Vec3 push = vehicle.forward().horizontal() * chosen.ahead;
    push.z = chosen.up;
    vehicle.setVelocity(vehicle.velocity() + push);
    vehicle.setSpin(chosen.pitch, chosen.roll, chosen.yaw);
}

void update() {
    constexpr float spinSpeed = 4.0F; /* radians per second */
    if (!instantStop && !spin && speedLimit == 0 && balance == 0) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        return;
    }
    const Input &input = padInput();
    if (instantStop && input.isHeld(buttons::l2) && input.isHeld(buttons::cross)) {
        vehicle.setVelocity({});
    }
    if (speedLimit != 0) {
        limitSpeed(vehicle);
    }
    if (spin) {
        vehicle.setSpin(0.0F, 0.0F, spinSpeed);
    } else if (balance != 0 && input.isHeld(buttons::r1)) {
        keepBalance(vehicle);
    }
}

} // namespace stunts
