#include "vehicle/crowd.hpp"

using namespace ol;

namespace {

/* The player's vehicle, or the player. */
Vec3 center;
Vec3 ahead;

Vec3 directionTo(const Entity &vehicle) {
    return (vehicle.position() - center).horizontal().normalized();
}

void attract(const Entity &vehicle) {
    constexpr float speed = 15.0F;  /* metres per second */
    constexpr float nearest = 7.0F; /* metres */
    if ((vehicle.position() - center).horizontalLength() > nearest) {
        Vec3 velocity = directionTo(vehicle) * -speed;
        velocity.z = vehicle.velocity().z;
        vehicle.setVelocity(velocity);
    }
}

void bounceOff(const Entity &vehicle) {
    constexpr float speed = 35.0F;
    constexpr Vec3 upwards = {.z = speed / 3.0F};
    vehicle.setVelocity((directionTo(vehicle) * speed) + upwards);
}

/* Only what is in the way. */
void shove(const Entity &vehicle) {
    constexpr float speed = 25.0F;
    constexpr Vec3 upwards = {.z = speed / 5.0F};
    const Vec3 direction = directionTo(vehicle);
    if (direction.dot(ahead) > 0.0F) {
        vehicle.setVelocity((direction * speed) + upwards);
    }
}

void blowUpOnCrash(float speed) {
    constexpr float crash = 6.0F; /* metres per second lost within one frame */
    constexpr float distance = 9.0F;
    constexpr uint32_t framesBetween = 30;
    static float before;
    static uint32_t last;
    if (before - speed > crash && frameNumber() - last > framesBetween) {
        last = frameNumber();
        explodeAt(center + (ahead.horizontal() * distance), ExplosionKind::Rocket, 1.0F);
    }
    before = speed;
}

Vehicle nearestVehicle() {
    constexpr float radius = 25.0F; /* metres */
    static Vehicle nearest;
    static float best;
    nearest = {};
    best = radius * 2.0F;
    eachNear(EntityKind::Vehicle, radius, [](const Entity &entity) {
        const float distance = entity.distanceTo(center);
        if (distance < best) {
            nearest = entity.asVehicle();
            best = distance;
        }
    });
    return nearest;
}

Vehicle carried;

/* It follows above the player's vehicle, or above the player. */
void carry(const Vec3 &velocity) {
    constexpr Vec3 above = {.z = 3.5F};
    constexpr float followSpeed = 8.0F; /* for each metre it is off */
    if (!crowd::carrying) {
        carried = {};
    } else if (carried) {
        carried.setVelocity(velocity + ((center + above - carried.position()) * followSpeed));
    } else {
        carried = nearestVehicle();
        if (!carried) {
            crowd::carrying = false;
            showHelp("There is no vehicle near you.");
        }
    }
}

Vehicle passing; /* the one that drives through others */
bool mayBeLeft;  /* from an earlier start of the menu, since the game keeps it until it is ended */

void endEarlierPassing() {
    const Vehicle own = mayBeLeft && areKnown(needs<noContactNeeds>) ? Player::current().vehicle() : Vehicle();
    if (own) {
        menu::natives::entityPassThroughNone.call(own);
        mayBeLeft = false;
    }
}

/* Lets the player's vehicle drive through the others. The game has room for a few of them, so the nearest go first. */
void passThrough(const Vehicle &own) {
    /* On, the game ends it after a frame or two without contact, so before a crash. */
    static constexpr bool endsByItself = false;
    constexpr uint32_t framesBetween = 5;
    constexpr float distances[] = {10.0F, 20.0F, 40.0F};
    if (passing.handle() && passing != own) {
        menu::natives::entityPassThroughNone.call(passing);
        passing = {};
    }
    if (!own || frameNumber() % framesBetween != 0) {
        return;
    }
    passing = own;
    menu::natives::entityPassThroughNone.call(own); /* the ones that are far away now take up room */
    for (const float radius : distances) {
        eachNear(EntityKind::Vehicle, radius, [](const Entity &other) {
            menu::natives::entityPassThrough.call(Player::current().vehicle(), other, endsByItself);
        });
    }
}

} // namespace

namespace crowd {

bool magnet;
bool pinball;
bool forcefield;
bool collisionBomb;
bool carrying;
bool noContact;

void reset() {
    passing = {};
    mayBeLeft = true;
}

void update() {
    constexpr uint32_t framesBetween = 3;
    constexpr float touchSpeed = 5.0F;
    endEarlierPassing();
    passThrough(noContact ? Player::current().vehicle() : Vehicle());
    if (!magnet && !pinball && !forcefield && !collisionBomb && !carrying && !carried.handle()) {
        return;
    }
    const Player player = Player::current();
    const Vehicle own = player.vehicle();
    const Entity moved = own ? Entity(own) : Entity(player);
    const Vec3 velocity = moved.velocity();
    const float speed = velocity.horizontalLength();
    center = moved.position();
    ahead = moved.forward();
    carry(velocity);
    if (!own) {
        return;
    }
    if (collisionBomb) {
        blowUpOnCrash(speed);
    }
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    if (magnet) {
        eachNear(EntityKind::Vehicle, 50.0F, attract);
    }
    if (pinball && speed > touchSpeed) {
        eachNear(EntityKind::Vehicle, 7.0F, bounceOff);
    }
    if (forcefield && speed > touchSpeed) {
        eachNear(EntityKind::Vehicle, 12.0F, shove);
    }
}

} // namespace crowd
