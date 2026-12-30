#include "weapon/weapon.hpp"

#include "common/bullet.hpp"
#include "common/fight.hpp"
#include "weapon/carried.hpp"
#include "weapon/flamethrower.hpp"
#include "weapon/quiet_explosions.hpp"
#include "weapon/sleep_bullets.hpp"
#include "weapon/special_bullets.hpp"

using namespace ol;

namespace {

constexpr float reach = 300.0F; /* metres */

int32_t explosive; /* 0 is off */
int32_t size;
bool oneShot;
bool fire;
bool pushing;
bool rapid;

float blastSize() {
    return static_cast<float>(size + 1);
}

/* A blast right in front of the player would kill them. */
bool isFar(const Vec3 &position) {
    constexpr float leastDistance = 7.0F;
    return Player::current().distanceTo(position) > leastDistance * blastSize();
}

/* More bullets than the gun shoots by itself. */
void shootRapidly() {
    constexpr uint32_t framesBetween = 3;
    constexpr int32_t damage = 40;
    const Input &input = padInput();
    const Player player = Player::current();
    if (frameNumber() % framesBetween != 0 || !input.isHeld(buttons::r2) || !input.isHeld(buttons::l2) ||
        player.vehicle()) {
        return;
    }
    RayEnd end;
    const Weapon weapon = player.inventory().currentWeapon();
    if (isGun(weapon) && cameraRay(reach, end)) {
        fireBullet(muzzle(), end.position, weapon, damage);
    }
}

void hitEntity(const Entity &entity) {
    constexpr float pushSpeed = 25.0F;
    if (pushing) {
        entity.push(cameraForward(), pushSpeed);
    }
    if (oneShot) {
        killEntity(entity);
    }
}

void frame() {
    if (rapid) {
        shootRapidly();
    }
    const bool isOn = explosive != 0 || oneShot || fire || pushing;
    RayEnd end;
    if (!isOn || !isPlayerShooting() || !cameraRay(reach, end) || !end.hit) {
        return;
    }
    if (isFar(end.position)) {
        if (explosive != 0) {
            explodeAt(end.position, chosenExplosion(explosive), blastSize());
        }
        if (fire) {
            explodeAt(end.position, ExplosionKind::Molotov, 1.0F);
        }
    }
    if (end.entity) {
        hitEntity(end.entity);
    }
}

constexpr const char *sizeNames[] = {"x1", "x2", "x3", nullptr};

const Setting settings[] = {
    {"explosive_bullets", explosive, explosionNames, 0},
    {"explosion_size", size, sizeNames, 0},
    {"one_shot_kill", oneShot, false},
    {"rapid_fire", rapid, false},
    {"fire_ammo", fire, false},
    {"push_bullets", pushing, false},
};

constexpr Item bulletItems[] = {
    Toggle("One shot kill", oneShot)
        .needs(needs<shotNeeds, natives::entitySetHealth, natives::vehicleExplode>)
        .about("People you shoot die, and vehicles explode"),
    Toggle("Sleep bullets", sleepBullets)
        .foundBy("knock out stun non-lethal")
        .needs(needs<sleepBulletNeeds>)
        .disabledWhile(oneShot, "Turn off \"One shot kill\" first")
        .about("People you shoot fall asleep, but don't die; explosions, fire and punches still kill"),
    Toggle("Rapid fire", rapid)
        .needs(needs<cameraRayNeeds, bulletNeeds>)
        .about("Aim with L2 and hold R2 to shoot many more bullets"),
    Choice("Explosive bullets", explosive, explosionNames)
        .needs(needs<shotNeeds, natives::pedExplosion>)
        .about("Your shots explode where they hit, but not close to you"),
    Choice("Explosion size", size, sizeNames)
        .partOf([] { return explosive != 0; })
        .withoutPosition()
        .about("How big the explosions of your shots are"),
    Toggle("Fire bullets", fire)
        .foundBy("ammo")
        .needs(needs<shotNeeds, natives::pedExplosion>)
        .about("Starts a fire where you hit, but not close to you"),
    Toggle("Forcefield bullets", pushing)
        .needs(needs<shotNeeds, natives::entitySetVelocity>)
        .about("What you shoot is thrown away from you"),
    Choice("Bullet type", bulletType, bulletTypeNames)
        .needs(needs<shotNeeds, specialBulletNeeds>)
        .about("Your gun also fires a rocket or a stun bullet; rockets not within 10 m"),
    Toggle("Guided rockets", guidedRockets)
        .needs(needs<guidedRocketNeeds>)
        .about("Turn the camera to steer your rockets while they fly"),
    Toggle("Flamethrower", flamethrower)
        .needs(needs<flamethrowerNeeds>)
        .about("Hold R2: fire comes from your hands, up to 12 m; also without a gun, on foot only"),
};

constexpr Item quietExplosionItems[] = {
    Toggle("No explosion effects", noExplosionEffects)
        .needs(needs<explosionNeeds>)
        .about("Explosions show no fire or smoke, but still do damage"),
    Toggle("No explosion camera shake", noExplosionShake)
        .needs(needs<explosionNeeds>)
        .about("The picture stays still when something explodes"),
};

} // namespace

const Feature bulletsFeature = {.settings = settings, .frame = frame};

const Rows bulletRows = bulletItems;
const Rows quietExplosionRows = quietExplosionItems;
