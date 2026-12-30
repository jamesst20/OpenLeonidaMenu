#include "vehicle/stunts.hpp"

#include "vehicle/plane_flight.hpp"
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

/* Pulls vehicles back for a moment and then lets them go. */
class Slingshot {
  public:
    void pull(const Vehicle &vehicle) {
        for (Pull &each : pulls_) {
            if (!each.vehicle || each.vehicle == vehicle) {
                each = {.vehicle = vehicle};
                return;
            }
        }
    }

    void update() {
        for (Pull &each : pulls_) {
            if (each.vehicle.handle()) {
                move(each);
            }
        }
    }

  private:
    struct Pull {
        Vehicle vehicle;
        float seconds = 0.0F;
    };

    static void move(Pull &pull) {
        constexpr float pullSeconds = 0.8F;
        constexpr float pullSpeed = 6.0F; /* metres per second */
        constexpr float launchSpeed = 50.0F;
        constexpr float launchUp = 1.5F;
        const Vehicle vehicle = pull.vehicle;
        if (!vehicle) {
            pull = {};
            return;
        }
        pull.seconds += frameSeconds();
        const bool isPulled = pull.seconds >= pullSeconds;
        const Vec3 forward = vehicle.forward().horizontal().normalized();
        Vec3 velocity = forward * (isPulled ? launchSpeed : -pullSpeed);
        velocity.z = isPulled ? launchUp : vehicle.velocity().z;
        vehicle.setVelocity(velocity);
        if (isPulled) {
            pull = {};
        }
    }

    static constexpr int32_t most = 16;
    Pull pulls_[most];
};

constinit Slingshot slingshot;

constexpr int32_t wheelie = 1;
constexpr int32_t stoppie = 2;
constexpr int32_t twoWheelsLeft = 3;
constexpr int32_t twoWheelsRight = 4;
constexpr float tilt = 0.5F; /* how far the nose or the side points up at most: 30 degrees */
constexpr float balanceSpeed = 1.5F;

/* The nearer it gets to the angle, the slower it rolls. It rolls back when it leans further. `side` is 1 for the wheels
 * on the left, and -1 for the ones on the right. */
void keepOnTwoWheels(const Vehicle &vehicle, float side) {
    constexpr float gain = 5.0F;
    if (roofUp(vehicle) <= 0.0F) {
        return;
    }
    const float speed = (tilt - (vehicle.right().z * side)) * gain;
    vehicle.setSpin(0.0F, (speed < balanceSpeed ? -speed : -balanceSpeed) * side, 0.0F);
}

void keepBalance(const Vehicle &vehicle) {
    const float nose = vehicle.forward().z;
    if (balance == wheelie && nose < tilt) {
        vehicle.setSpin(balanceSpeed, 0.0F, 0.0F);
    } else if (balance == stoppie && nose > -tilt) {
        vehicle.setSpin(-balanceSpeed, 0.0F, 0.0F);
    } else if (balance == twoWheelsLeft) {
        keepOnTwoWheels(vehicle, 1.0F);
    } else if (balance == twoWheelsRight) {
        keepOnTwoWheels(vehicle, -1.0F);
    }
}

void limitSpeed(const Vehicle &vehicle) {
    Vec3 velocity = vehicle.velocity();
    const float speed = velocity.horizontalLength() * kmh;
    const auto most = static_cast<float>(speedLimit);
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
    "Kickflip", "Backflip", "Bunny hop", "360 spin", "Launch", "Front flip", "Slingshot", nullptr,
};
static_assert(count(trickNames) == count(tricks) + 2, "one name for each trick, and the slingshot");

int32_t speedLimit;

int32_t balance;
const char *const balanceNames[] = {"Off", "Wheelie", "Stoppie", "Two wheels, left", "Two wheels, right", nullptr};

bool isStopping() {
    const Input &input = padInput();
    return instantStop && input.isHeld(buttons::l2) && input.isHeld(buttons::cross);
}

void runTrick() {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
        return;
    }
    doTrick(vehicle, trick);
}

void doTrick(const Vehicle &vehicle, int32_t number) {
    if (number == count(tricks)) {
        slingshot.pull(vehicle);
        return;
    }
    const Trick &chosen = tricks[number];
    Vec3 push = vehicle.forward().horizontal() * chosen.ahead;
    push.z = chosen.up;
    vehicle.setVelocity(vehicle.velocity() + push);
    vehicle.setSpin(chosen.pitch, chosen.roll, chosen.yaw);
}

void update() {
    constexpr float spinSpeed = 4.0F; /* radians per second */
    slingshot.update();
    if (!instantStop && !spin && speedLimit == 0 && balance == 0) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        return;
    }
    const Input &input = padInput();
    if (isStopping()) {
        vehicle.setVelocity({});
    }
    if (speedLimit != 0) {
        limitSpeed(vehicle);
    }
    if (planeFlight::isFlying()) {
        return;
    }
    if (spin) {
        vehicle.setSpin(0.0F, 0.0F, spinSpeed);
    } else if (balance != 0 && input.isHeld(buttons::r1)) {
        keepBalance(vehicle);
    }
}

} // namespace stunts
