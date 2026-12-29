#include "vehicle/car_weapons.hpp"

using namespace ol;

namespace carWeapons {

namespace {

/* --- What falls ------------------------------------------------------------------------------ */

/* A flare or a bomb. It flies in a curve and leaves sparks behind. */
class Falling {
  public:
    enum class Kind : uint8_t { None, Flare, Bomb };

    constexpr Falling() = default;
    Falling(Kind kind, const Vec3 &position, const Vec3 &velocity)
        : position_(position), velocity_(velocity), kind_(kind) {}

    [[nodiscard]] bool isOver() const { return kind_ == Kind::None; }

    /* `owner` is the vehicle that it came from. */
    void update(const Entity &owner) {
        constexpr float longestFall = 15.0F; /* seconds */
        constexpr float burnSeconds = 10.0F;
        seconds_ += frameSeconds();
        if (kind_ == Kind::Flare) {
            shine();
        }
        if (hasLanded_) {
            if (seconds_ > burnSeconds) {
                end();
            }
        } else if (seconds_ > longestFall) {
            end();
        } else {
            fall(owner);
        }
    }

    void end() {
        stopParticle(flame_);
        *this = {};
    }

  private:
    void shine() const {
        constexpr float range = 14.0F; /* metres */
        constexpr float strength = 25.0F;
        constexpr Vec3 above = {.z = 0.5F};
        menu::natives::light.call(position_ + above, 255, 45, 25, range, strength);
    }

    void fall(const Entity &owner) {
        constexpr Particle sparks = {.effect = 0xa0dba305, .file = 0x48f634ad};
        constexpr uint32_t framesBetween = 3;
        const Vec3 from = position_;
        velocity_.z -= gravity * frameSeconds();
        position_ += velocity_ * frameSeconds();
        if (loadParticles(sparks.file) && frameNumber() % framesBetween == 0) {
            burstParticleAt(sparks, position_, 1.0F);
        }
        RayEnd end;
        float surface = 0.0F;
        if (castRay(from, position_, RayKind::Everything, owner, end) && end.hit) {
            land(end);
        } else if (surfaceBelow(from, surface) && position_.z < surface) { /* a ray does not meet water */
            position_.z = surface;
            land({.hit = true, .position = position_});
        }
    }

    void land(const RayEnd &place) {
        constexpr Particle flame = {.effect = 0x50d6a685, .file = 0xb7b61ed2};
        constexpr int32_t natural = 0;
        position_ = place.position;
        if (kind_ == Kind::Bomb) {
            explodeAt(position_, ExplosionKind::Plane, 1.0F);
            end();
        } else if (place.entity) {
            menu::natives::entityBurn.call(place.entity, 1.0F, 0, 0);
            end();
        } else {
            hasLanded_ = true;
            seconds_ = 0.0F;
            flame_ = loadParticles(flame.file) ? placeParticle(flame, position_, 1.0F, natural) : 0;
        }
    }

    Vec3 position_;
    Vec3 velocity_;
    float seconds_ = 0.0F; /* in the air, or on the ground */
    int32_t flame_ = 0;
    Kind kind_ = Kind::None;
    bool hasLanded_ = false;
};

constinit Falling falling[12];

/* In place of the oldest one when there are too many. */
void release(const Falling &fresh) {
    static int32_t next;
    falling[next].end();
    falling[next] = fresh;
    next = (next + 1) % count(falling);
}

/* --- Weapons --------------------------------------------------------------------------------- */

/* The hood, or the nose of an aircraft. `side` is from -1 to 1. */
Vec3 frontOf(const Vehicle &vehicle, float side) {
    constexpr float before = 0.5F; /* metres */
    constexpr float width = 0.6F;  /* a part of the way to its side */
    const Bounds bounds = propBounds(vehicle);
    return vehicle.position() + (vehicle.forward() * (bounds.max.y + before)) +
           (vehicle.right() * (bounds.max.x * width * side));
}

void fireMachineGun(const Vehicle &vehicle) {
    constexpr Weapon gun = Weapon::AdBM350;
    constexpr int32_t damage = 40;
    constexpr float reach = 200.0F;
    constexpr float flashRange = 4.0F;
    constexpr float flashStrength = 10.0F;
    static bool isLeft;
    if (!canFire(gun)) {
        showProblem("The game has not loaded this weapon yet.");
        return;
    }
    isLeft = !isLeft;
    const Vec3 from = frontOf(vehicle, isLeft ? -1.0F : 1.0F);
    fireBullet(from, from + (vehicle.forward() * reach), gun, damage);
    menu::natives::light.call(from, 255, 170, 70, flashRange, flashStrength);
}

/* At what is in front, as holding R3 turns the camera around. */
template <ExplosionKind kind> void blowUpAhead(const Vehicle &vehicle) {
    constexpr float nearest = 10.0F; /* metres */
    constexpr float reach = 60.0F;
    constexpr Vec3 above = {.z = 1.0F};
    constexpr Vec3 drop = {.z = -5.0F}; /* at the end of its reach, to meet the road */
    const Vec3 forward = vehicle.forward();
    const Vec3 from = vehicle.position() + (forward.horizontal() * nearest) + above;
    RayEnd aim;
    if (castRay(from, from + (forward * reach) + drop, RayKind::Everything, vehicle, aim)) {
        explodeAt(aim.position, kind, 1.0F);
    }
}

void fireFlare(const Vehicle &vehicle) {
    constexpr float speed = 35.0F; /* metres per second */
    constexpr Vec3 upwards = {.z = 8.0F};
    const Vec3 velocity = vehicle.velocity() + (vehicle.forward() * speed) + upwards;
    release({Falling::Kind::Flare, frontOf(vehicle, 0.0F), velocity});
}

void dropBomb(const Vehicle &vehicle) {
    constexpr float lowest = 20.0F; /* metres, to be out of its reach */
    constexpr float below = 1.0F;
    if (vehicle.height() < lowest) {
        showProblem("Fly higher to drop bombs.");
        return;
    }
    const Vec3 belly = vehicle.position() + Vec3{.z = propBounds(vehicle).min.z - below};
    release({Falling::Kind::Bomb, belly, vehicle.velocity()});
}

struct CarWeapon {
    void (*fire)(const Vehicle &vehicle);
    uint32_t framesBetween;
};

constexpr CarWeapon weapons[] = {
    {.fire = fireMachineGun, .framesBetween = 3},
    {.fire = blowUpAhead<ExplosionKind::Grenade>, .framesBetween = 20},
    {.fire = blowUpAhead<ExplosionKind::Rocket>, .framesBetween = 30},
    {.fire = blowUpAhead<ExplosionKind::Molotov>, .framesBetween = 30},
    {.fire = fireFlare, .framesBetween = 20},
    {.fire = dropBomb, .framesBetween = 15},
};

} // namespace

int32_t weapon;
const char *const weaponNames[] = {
    "Off", "Machine gun", "Grenade", "Rocket", "Molotov", "Flare", "Bombs (in the air)", nullptr,
};
static_assert(count(weaponNames) == count(weapons) + 2, "one name for each weapon");

void update() {
    static uint32_t last;
    for (Falling &each : falling) {
        if (!each.isOver()) {
            each.update(Player::current().lastVehicle());
        }
    }
    if (weapon == 0 || !padInput().isHeld(buttons::r3)) {
        return;
    }
    const CarWeapon &chosen = weapons[weapon - 1];
    const Vehicle vehicle = Player::current().vehicle();
    if (vehicle && frameNumber() - last >= chosen.framesBetween) {
        last = frameNumber();
        chosen.fire(vehicle);
    }
}

} // namespace carWeapons
