#include "vehicle/flight_model.hpp"

#include "ol/motion.hpp"

using namespace ol;

namespace flight {

namespace {

/* Metres per second, in each second. */
constexpr float thrust = 12.0F;   /* when it stands still; at top speed only as much as the air takes */
constexpr float airDrag = 3.0F;   /* at top speed */
constexpr float airBrake = 10.0F; /* L2, less below the take-off speed */

/* Radians per second. */
constexpr float pitchSpeed = 1.1F;
constexpr float rollSpeed = 2.2F;
constexpr float rudderSpeed = 0.5F;
constexpr float bankedTurn = 0.6F;  /* with a wing straight down */
constexpr float levelSpeed = 0.9F;  /* back to level wings when the stick is let go */
constexpr float noseFollows = 1.5F; /* the nose follows the fall in a stall */

/* In metres, for the middle of the vehicle. */
constexpr float onGround = 1.5F;
constexpr float offGround = 2.0F;
constexpr float inAir = 3.0F;

/* A part of the way to a goal which is about the same in one long step as in two short ones. */
float partOfWay(float rate, float seconds) {
    const float way = rate * seconds;
    return way / (1.0F + way);
}

float speedAhead(const Vec3 &velocity, const Attitude &attitude) {
    return velocity.dot(attitude.forward);
}

/* How much of its weight the wings carry, from 0 to 1. Air that comes from below or behind carries nothing. */
float liftFor(const Vec3 &velocity, const Attitude &attitude, const Speeds &speeds) {
    const float part = clamp(speedAhead(velocity, attitude) / speeds.takeOff, 0.0F, 1.0F);
    return part * part;
}

float nearer(float from, float to, float part) {
    return from + ((to - from) * part);
}

bool isPulled(const Controls &controls) {
    constexpr float pulled = 0.45F;  /* two thirds of the way, see shaped() */
    constexpr float straight = 0.5F; /* or else the driver only steers */
    return controls.pitch > pulled && controls.roll < straight && controls.roll > -straight;
}

} // namespace

Speeds speedsFor(float top) {
    constexpr float usual = 18.0F; /* 65 km/h */
    constexpr float most = 0.55F;  /* of the top speed */
    return {.takeOff = clamp(top * most, 0.0F, usual), .top = top};
}

Vec3 nextVelocity(const Vec3 &velocity, const Attitude &attitude, const Controls &controls, const Speeds &speeds,
                  float seconds) {
    constexpr float standing = 0.1F;
    constexpr float grip = 3.0F;     /* how fast it flies where the nose points, per second */
    constexpr float sideways = 0.6F; /* of the lift, with a wing straight down */
    const float speed = velocity.length();
    const Vec3 way = speed > standing ? velocity * (1.0F / speed) : attitude.forward;
    const float lift = liftFor(velocity, attitude, speeds);
    const float part = speed / speeds.top;

    const float pull = controls.throttle ? thrust - ((thrust - airDrag) * part * part) : 0.0F;
    const float wind = clamp(speed / speeds.takeOff, 0.0F, 1.0F);
    const float drag = (airDrag * part * part) + (controls.brake ? airBrake * wind * wind : 0.0F);
    Vec3 next = way * clamp(speed - (drag * seconds), 0.0F, speed);
    next += attitude.forward * (clamp(pull, 0.0F, thrust) * seconds);

    /* Lift only turns the way, so a climb costs speed and a dive gives some. */
    const float carried = lift * (sideways + ((1.0F - sideways) * attitude.up().z));
    const Vec3 upwards = Vec3{.z = 1.0F} - (way * way.z);
    next.z -= gravity * seconds;
    next += upwards * (gravity * carried * seconds);

    const float nextSpeed = next.length();
    const Vec3 nextWay = next.normalized();
    const Vec3 turned = nextWay + ((attitude.forward - nextWay) * partOfWay(grip * lift, seconds));
    return turned.normalized() * nextSpeed;
}

Spin spinFor(const Vec3 &velocity, const Attitude &attitude, const Controls &controls, const Speeds &speeds) {
    constexpr float leastControl = 0.2F;
    const float ahead = speedAhead(velocity, attitude);
    const float control = clamp(ahead / speeds.takeOff, leastControl, 1.0F);
    const float up = attitude.up().z;
    const float bank = attitude.right.z; /* to the left */

    Spin spin = {.pitch = controls.pitch * pitchSpeed * control, .roll = controls.roll * rollSpeed * control};
    if (controls.pitch == 0.0F && controls.roll == 0.0F) {
        const float shorterWay = bank >= 0.0F ? 1.0F : -1.0F;
        spin.roll = (up > 0.0F ? bank : shorterWay) * levelSpeed;
    }
    spin.yaw = ((controls.yaw * rudderSpeed) + (bank * bankedTurn * attitude.forward.horizontalLength())) * control;

    const float fromBelow = velocity.normalized().dot(attitude.up());
    const float overBack = fromBelow > 0.0F ? 1.0F : -1.0F;
    const float stall = 1.0F - liftFor(velocity, attitude, speeds);
    spin.pitch += (ahead < 0.0F ? overBack : fromBelow) * noseFollows * stall;
    return spin;
}

bool Flight::canStart(const Body &body, const Controls &controls, const Speeds &speeds) const {
    constexpr float upright = 0.7F;
    if (restSeconds_ > 0.0F) {
        return false;
    }
    if (body.height > inAir) {
        return body.velocity.length() >= speeds.takeOff;
    }
    return !mustLetGo_ && isPulled(controls) && body.height > -onGround && body.attitude.up().z > upright &&
           speedAhead(body.velocity, body.attitude) >= speeds.takeOff;
}

bool Flight::hasEnded(const Body &body, const Controls &controls, const Speeds &speeds) const {
    constexpr float climbing = 1.0F; /* metres per second */
    constexpr float tooSlow = 0.8F;  /* of the take-off speed */
    constexpr float hitsGround = 1.0F;
    if (!hasLeftGround_) {
        return !isPulled(controls) || speedAhead(body.velocity, body.attitude) < speeds.takeOff * tooSlow;
    }
    const bool isHeldUp = body.height < inAir && body.velocity.z - given_.z > hitsGround;
    return isHeldUp || (body.height < onGround && body.velocity.z < climbing);
}

bool Flight::update(const Body &body, const Controls &controls, const Speeds &speeds, float seconds, Motion &motion) {
    constexpr float letGo = 0.3F;
    constexpr float crash = 4.0F; /* metres per second, in one frame */
    constexpr float crashRest = 0.5F;
    constexpr float mostFall = 1.5F;
    constexpr float hop = 3.0F;
    constexpr float spinGrip = 8.0F;
    restSeconds_ = clamp(restSeconds_ - seconds, 0.0F, crashRest);
    mustLetGo_ = mustLetGo_ && controls.pitch > letGo;
    Vec3 velocity = body.velocity;
    if (!isFlying_) {
        if (!canStart(body, controls, speeds)) {
            return false;
        }
        isFlying_ = true;
        hasLeftGround_ = body.height > inAir;
        spin_ = {};
        velocity.z += hasLeftGround_ ? 0.0F : hop;
    } else {
        const Vec3 change = velocity - given_;
        hasLeftGround_ = hasLeftGround_ || body.height > offGround;
        if (hasEnded(body, controls, speeds)) {
            end();
            mustLetGo_ = true;
            return false;
        }
        if (change.length() > crash) {
            end();
            restSeconds_ = crashRest;
            return false;
        }
        /* The game's own gravity is in there. The model has its own, also for frames that the menu missed. */
        if (change.z < 0.0F && change.z > -mostFall) {
            velocity.z = given_.z;
        }
    }

    const Spin wanted = spinFor(velocity, body.attitude, controls, speeds);
    const float part = partOfWay(spinGrip, seconds);
    spin_ = {
        .pitch = nearer(spin_.pitch, wanted.pitch, part),
        .roll = nearer(spin_.roll, wanted.roll, part),
        .yaw = nearer(spin_.yaw, wanted.yaw, part),
    };
    given_ = nextVelocity(velocity, body.attitude, controls, speeds, seconds);
    motion = {.velocity = given_, .spin = spin_};
    return true;
}

void Flight::end() {
    isFlying_ = false;
    hasLeftGround_ = false;
    mustLetGo_ = false;
    restSeconds_ = 0.0F;
}

} // namespace flight
