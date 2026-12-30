#include "weapon/weapon.hpp"

#include "common/bullet.hpp"
#include "misc/misc.hpp"
#include "weapon/carried.hpp"
#include "weapon/shot_mode.hpp"

using namespace ol;

namespace {

constexpr int32_t damage = 100;

bool airstrike;
bool tenfold;
int32_t mode;
int32_t slowAim;
bool invisible;
bool triggerbot;
bool laser;
int32_t laserColor;
int32_t impact;
bool firework;

ShotMode chosenMode() {
    return static_cast<ShotMode>(mode);
}

/* --- Bullets --------------------------------------------------------------------------------- */

Weapon heldWeapon() {
    return Player::current().inventory().currentWeapon();
}

/* More bullets, a little off to every side. */
void fireMore(const Vec3 &target) {
    constexpr int32_t more = 9;
    constexpr float spread = 0.03F;
    const Weapon weapon = heldWeapon();
    if (!isGun(weapon)) {
        return;
    }
    const Vec3 from = muzzle();
    const float off = from.distance(target) * spread;
    for (int32_t i = 0; i < more; i++) {
        const Vec3 aside = {
            .x = randomBetween(-off, off),
            .y = randomBetween(-off, off),
            .z = randomBetween(-off, off),
        };
        fireBullet(from, target + aside, weapon, damage);
    }
}

/* Some blasts around a place, one after the other. */
class Airstrike {
  public:
    void call(const Vec3 &place) {
        constexpr float leastDistance = 10.0F; /* metres */
        constexpr uint32_t frames = 60;
        if (Player::current().distanceTo(place) > leastDistance) {
            place_ = place;
            framesLeft_ = frames;
        }
    }

    void update() {
        constexpr uint32_t blasts = 4;
        constexpr uint32_t framesBetween = 8;
        constexpr float radius = 4.0F;
        if (framesLeft_ == 0) {
            return;
        }
        framesLeft_--;
        if (framesLeft_ < blasts * framesBetween && framesLeft_ % framesBetween == 0) {
            explodeAt(randomAround(place_, 0.0F, radius), ExplosionKind::Rocket, 1.0F);
        }
    }

  private:
    Vec3 place_;
    uint32_t framesLeft_ = 0;
};

Airstrike strike;

/* --- Aiming ---------------------------------------------------------------------------------- */

constexpr const char *slowNames[] = {"Off", "While aiming", "While shooting", nullptr};
constexpr int32_t whileAiming = 1;
constexpr int32_t whileShooting = 2;

struct LightColor {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
};

constexpr const char *laserNames[] = {"Red", "Green", "Blue", "White", "Yellow", "Pink", "Cyan", "Orange", nullptr};
constexpr LightColor laserColors[] = {
    {.red = 255, .green = 0, .blue = 0},   {.red = 0, .green = 255, .blue = 0},
    {.red = 0, .green = 60, .blue = 255},  {.red = 255, .green = 255, .blue = 255},
    {.red = 255, .green = 230, .blue = 0}, {.red = 255, .green = 60, .blue = 200},
    {.red = 0, .green = 255, .blue = 255}, {.red = 255, .green = 120, .blue = 0},
};
static_assert(count(laserNames) == count(laserColors) + 1, "one name for each color");

uint32_t laserSample(const Item & /*item*/) {
    const LightColor &color = laserColors[laserColor];
    return rgb(color.red, color.green, color.blue);
}

void shineLaser(const Vec3 &place) {
    constexpr float before = 0.1F; /* the surface, in metres */
    constexpr float radius = 0.35F;
    constexpr float strength = 60.0F;
    const LightColor &color = laserColors[laserColor];
    menu::natives::light.call(place - (cameraForward() * before), color.red, color.green, color.blue, radius, strength);
}

/* Shoots by itself when the player aims at somebody. */
void pullTrigger(const RayEnd &end) {
    constexpr uint32_t framesBetween = 8;
    static uint32_t last;
    const Weapon weapon = heldWeapon();
    if (frameNumber() - last >= framesBetween && end.entity.asPerson().isAlive() && isGun(weapon)) {
        fireBullet(muzzle(), end.position, weapon, damage);
        last = frameNumber();
    }
}

void whileAimingAt(const RayEnd &end) {
    if (laser && end.hit) {
        shineLaser(end.position);
    }
    if (triggerbot) {
        pullTrigger(end);
    }
    if (chosenMode() == ShotMode::Magnet && end.hit) {
        useMagnet(end.position);
    }
}

/* --- Effects --------------------------------------------------------------------------------- */

/* The names begin with "Off". */
constexpr const char *impactNames[] = {
    "Off",         "Firework", "Flashbang", "Rocket blast", "Sparks", "Electric", "Embers",
    "Blood burst", "Glass",    "Dust",      "Sand",         "Water",  nullptr,
};
constexpr Particle impacts[] = {
    Particle::named("exp_grd_firework", "exp_core"),
    Particle::named("exp_grd_flashbang", "exp_core"),
    Particle::named("exp_air_rpg", "exp_core"),
    Particle::named("ent_sht_sparks", "ent_core"),
    Particle::named("ent_sht_electric_sparks", "ent_core"),
    Particle::named("weap_bul_entry_embers", "weap_core"),
    Particle::named("blood_explosion", "core"),
    Particle::named("glass_smash", "code_core"),
    Particle::named("col_bang_generic_dust", "core"),
    Particle::named("col_bang_sand", "core"),
    Particle::named("water_splash_obj_in", "code_core"),
};
static_assert(count(impactNames) == count(impacts) + 2, "one name for each effect");
constexpr const Particle &fireworkEffect = impacts[0];

void showFirework() {
    constexpr uint32_t rightHand = 0xb35aba83;
    constexpr float scale = 0.3F;
    if (loadParticles(fireworkEffect.file)) {
        burstParticle(fireworkEffect, Player::current(), rightHand, scale);
    }
}

void showImpact(const Vec3 &place) {
    const Particle &effect = impacts[impact - 1];
    if (loadParticles(effect.file)) {
        burstParticleAt(effect, place, 1.0F);
    }
}

/* --- Every frame ----------------------------------------------------------------------------- */

void onShot(const RayEnd &end) {
    if (firework) {
        showFirework();
    }
    if (!end.hit) {
        return;
    }
    if (impact != 0) {
        showImpact(end.position);
    }
    if (tenfold) {
        fireMore(end.position);
    }
    if (airstrike) {
        strike.call(end.position);
    }
    useShotMode(chosenMode(), end);
}

EntitySwitch invisibleWeapon(invisible, [](const Entity &player, bool on) {
    menu::natives::pedWeaponVisible.call(player, !on, 0, 0, 0);
});

void frame() {
    constexpr float reach = 250.0F; /* metres */
    const Player player = Player::current();
    const Input &input = padInput();
    const bool isAiming = input.isHeld(buttons::l2) && !player.vehicle();
    invisibleWeapon.update(player);
    strike.update();
    updateGrapple();
    if (isAiming && (slowAim == whileAiming || (slowAim == whileShooting && input.isHeld(buttons::r2)))) {
        World::slowDown(0.5F);
    }
    const bool isAnyOn =
        airstrike || tenfold || chosenMode() != ShotMode::Off || impact != 0 || firework || laser || triggerbot;
    const bool hasShot = isAnyOn && isPlayerShooting();
    RayEnd end;
    if (!isAnyOn || (!isAiming && !hasShot) || !cameraRay(reach, end)) {
        return;
    }
    if (isAiming) {
        whileAimingAt(end);
    }
    if (hasShot) {
        onShot(end);
    }
}

const Setting settings[] = {
    {"airstrike_gun", airstrike, false},
    {"tenfold_bullets", tenfold, false},
    {"gun_mode", mode, shotModeNames, 0},
    {"magnet_gun_pulls", magnetTarget, magnetTargetNames, 0},
    {"slow_aim", slowAim, slowNames, 0},
    {"aim_night_vision", aimNightVision, false},
    {"invisible_weapon", invisible, false},
    {"triggerbot", triggerbot, false},
    {"aim_snap", aimSnap, false},
    {"laser", laser, false},
    {"laser_color", laserColor, laserNames, 0},
    {"impact_fx", impact, impactNames, 0},
    {"firework_muzzle", firework, false},
};

constexpr Item aimModeItems[] = {
    Choice("Slow motion aim", slowAim, slowNames)
        .needs(needs<World::slowMotionNeeds>)
        .about("Slows the game down while you aim with L2, or only while you also shoot"),
    Toggle("Aim snap", aimSnap)
        .needs(needs<aimbotNeeds>)
        .about("Turns the camera to the nearest target for a moment when you press L2"),
    Toggle("Triggerbot", triggerbot)
        .needs(needs<cameraRayNeeds, bulletNeeds>)
        .about("Shoots by itself when you aim at somebody with L2"),
    Toggle("Night vision while aiming", aimNightVision)
        .needs(needs<effectNeeds>)
        .about("Goes on when you aim with L2, and off again"),
    Toggle("Laser sight", laser)
        .needs(needs<cameraRayNeeds, menu::natives::light>)
        .about("A small light on the place you aim at with L2"),
    Choice("Laser colour", laserColor, laserNames).partOf(laser).color(laserSample).about("The colour of that light"),
};

constexpr Item invisibleWeaponItems[] = {
    Toggle("Invisible weapon", invisible)
        .needs(needs<menu::natives::pedWeaponVisible>)
        .about("Only the look: it still shoots"),
};

constexpr Item moreBulletItems[] = {
    Toggle("Tenfold bullets", tenfold)
        .needs(needs<shotNeeds, bulletNeeds>)
        .about("Each shot fires nine more bullets around it"),
    Toggle("Airstrike gun", airstrike)
        .needs(needs<shotNeeds, natives::pedExplosion>)
        .about("Four rockets fall on the place you shoot, if it is more than 10 m away"),
};

constexpr Item impactItems[] = {
    Choice("Hit effect", impact, impactNames)
        .foundBy("impact fx")
        .needs(needs<shotNeeds, particleNeeds, natives::particleStartAt>)
        .about("An effect where your shots hit; it does no damage"),
    Toggle("Muzzle fireworks", firework)
        .needs(needs<shotNeeds, particleNeeds>)
        .about("Fireworks at your hand with every shot"),
};

constexpr Item gunModeItems[] = {
    Choice("Gun mode", mode, shotModeNames)
        .needs(needs<shotNeeds, Entity::moveNeeds, addresses::entityObject>)
        .about("What your shots do; Magnet already works while you aim with L2"),
    Choice("Magnet pulls", magnetTarget, magnetTargetNames)
        .partOf([] { return mode == static_cast<int32_t>(ShotMode::Magnet); })
        .about("What comes from up to 60 m to the place you aim at with L2"),
};

} // namespace

const Feature gunModesFeature = {.settings = settings, .frame = frame};

const Rows aimModeRows = aimModeItems;
const Rows invisibleWeaponRows = invisibleWeaponItems;
const Rows moreBulletRows = moreBulletItems;
const Rows impactRows = impactItems;
const Rows gunModeRows = gunModeItems;
