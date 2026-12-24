#include "vehicle/gadgets.hpp"

#include "teleport/teleport.hpp"

using namespace ol;

namespace gadgets {

namespace {

/* --- Weapons --------------------------------------------------------------------------------- */

struct CarWeapon {
    ExplosionKind kind;
    uint32_t framesBetween;
};

constexpr CarWeapon weapons[] = {
    {.kind = ExplosionKind::Grenade, .framesBetween = 20},
    {.kind = ExplosionKind::Rocket, .framesBetween = 30},
    {.kind = ExplosionKind::Molotov, .framesBetween = 30},
};

/* At what is in front, as holding R3 turns the camera around. */
void shoot(const Vehicle &vehicle) {
    constexpr float nearest = 10.0F; /* metres */
    constexpr float reach = 60.0F;
    constexpr Vec3 above = {.z = 1.0F};
    constexpr Vec3 drop = {.z = -5.0F}; /* at the end of its reach, to meet the road */
    static uint32_t last;
    const CarWeapon &chosen = weapons[weapon - 1];
    if (frameNumber() - last < chosen.framesBetween) {
        return;
    }
    const Vec3 forward = vehicle.forward();
    const Vec3 from = vehicle.position() + (forward.horizontal() * nearest) + above;
    RayEnd aim;
    if (castRay(from, from + (forward * reach) + drop, RayKind::Everything, vehicle, aim)) {
        last = frameNumber();
        explodeAt(aim.position, chosen.kind, 1.0F);
    }
}

/* --- Hydraulics ------------------------------------------------------------------------------ */

/* Kicks the vehicle up on the side away from where the stick points. */
void hop(const Vehicle &vehicle) {
    constexpr Vec3 up = {.z = 1.0F};
    constexpr float kickSpeed = 3.5F;
    constexpr float tiltSpeed = 1.5F / 127.0F; /* radians per second, for each step of the stick */
    const Stick stick = padInput().leftStick;
    vehicle.push(up, kickSpeed);
    vehicle.setSpin(static_cast<float>(-stick.y) * tiltSpeed, static_cast<float>(stick.x) * tiltSpeed, 0.0F);
}

/* --- Auto-drive ------------------------------------------------------------------------------ */

class AutoDriver {
  public:
    void start(const Vehicle &vehicle, const Vec3 &destination) {
        constexpr float speed = 25.0F;
        constexpr int32_t style = 0x104083;
        constexpr float stopDistance = 10.0F;
        vehicle_ = vehicle;
        destination_ = destination;
        stillSeconds_ = 0.0F;
        menu::natives::pedDriveTo.call(Player::current(), vehicle, destination, speed, style, 1, stopDistance,
                                       stopDistance, 0, 0);
    }

    void stop() {
        if (vehicle_.handle()) {
            Player::current().stop();
        }
        vehicle_ = {};
        autoDrive = false;
    }

    void watch(const Vehicle &vehicle) {
        constexpr float arrived = 15.0F; /* metres */
        constexpr float endOfRoad = 250.0F;
        constexpr float endOfRoadSeconds = 10.0F;
        constexpr float waitingSpeed = 0.5F;
        const float distance = (destination_ - vehicle.position()).horizontalLength();
        const bool isStill = vehicle.velocity().horizontalLength() < waitingSpeed;
        stillSeconds_ = isStill ? stillSeconds_ + frameSeconds() : 0.0F;
        if (vehicle != vehicle_) {
            stop();
        } else if (distance < arrived) {
            stop();
            showHelp("You have arrived.");
        } else if (stillSeconds_ > endOfRoadSeconds && distance < endOfRoad) {
            stop();
            showHelp("The road goes no nearer.");
        }
    }

  private:
    Vehicle vehicle_;
    Vec3 destination_;
    float stillSeconds_ = 0.0F;
};

AutoDriver driver;

/* --- Damage ---------------------------------------------------------------------------------- */

void breakPart(uint32_t part) {
    menu::natives::vehicleBreak.call(Player::current().lastVehicle(), part, 1.0F, 1, 0, 0, 0, 0);
}

} // namespace

int32_t weapon;
const char *const weaponNames[] = {"Off", "Grenade", "Rocket", "Molotov", nullptr};
static_assert(count(weaponNames) == count(weapons) + 2, "one name for each weapon");

bool hydraulics;
bool autoDrive;

void changeAutoDrive() {
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    Vec3 destination;
    if (!autoDrive) {
        driver.stop();
    } else if (!vehicle || menu::natives::pedSeat.call<int32_t>(player) != seats::driver) {
        autoDrive = false;
        showHelp("Sit at the wheel of a vehicle first.");
    } else if (!findWaypoint(destination)) {
        autoDrive = false;
        showHelp("Set a waypoint on the map first.");
    } else {
        destination.z = vehicle.position().z + 1.0F;
        driver.start(vehicle, destination);
    }
}

void burstTyres() {
    constexpr uint32_t tyres = 0x85be39be;
    breakPart(tyres);
}

void destroyBody() {
    constexpr uint32_t bodyParts[] = {0xdd48ef5e, 0x87c4912b, 0xbf7dcc43, 0x7570e9f7};
    for (const uint32_t part : bodyParts) {
        breakPart(part);
    }
}

void update() {
    constexpr float onGround = 1.5F; /* metres */
    const Vehicle vehicle = Player::current().vehicle();
    if (autoDrive) {
        driver.watch(vehicle);
    }
    if (!vehicle) {
        return;
    }
    if (weapon != 0 && padInput().isHeld(buttons::r3)) {
        shoot(vehicle);
    }
    if (hydraulics && padInput().isPressed(buttons::l1) && vehicle.height() < onGround) {
        hop(vehicle);
    }
}

} // namespace gadgets
