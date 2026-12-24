#include "weapon/flamethrower.hpp"

#include "weapon/weapon.hpp"

using namespace ol;

bool flamethrower;

namespace {

/* The effect points up by itself. */
void showFlames(const Vec3 &from, const Vec3 &way) {
    constexpr Particle flames = Particle::named("ent_sht_dir_flame", "ent_core");
    constexpr uint32_t framesBetween = 2;
    if (!loadParticles(flames.file) || frameNumber() % framesBetween != 0) {
        return;
    }
    const float pitch = headingOf(-way.z, way.horizontalLength());
    burstParticleAt(flames, from, 1.0F, {.x = pitch - (pi / 2.0F), .z = headingOf(way.x, way.y)});
}

void burn(const Vec3 &from, const Vec3 &way) {
    constexpr float reach = 12.0F; /* metres */
    constexpr float leastDistance = 5.0F;
    constexpr uint32_t framesBetween = 10;
    constexpr uint32_t groundFrames = 30;
    const Player player = Player::current();
    RayEnd end;
    if (frameNumber() % framesBetween != 0 || !castRay(from, from + (way * reach), RayKind::Everything, player, end) ||
        !end.hit) {
        return;
    }
    if (end.entity) {
        if (!menu::natives::entityBurning.call<bool>(end.entity)) {
            menu::natives::entityBurn.call(end.entity, 1.0F, 0, 0);
        }
    } else if (frameNumber() % groundFrames == 0 && player.distanceTo(end.position) > leastDistance) {
        explodeAt(end.position, ExplosionKind::Molotov, 1.0F);
    }
}

void frame() {
    if (!flamethrower || !padInput().isHeld(buttons::r2) || Player::current().vehicle()) {
        return;
    }
    const Vec3 from = muzzle();
    const Vec3 way = cameraForward();
    showFlames(from, way);
    burn(from, way);
}

constexpr Setting settings[] = {
    {"flamethrower", flamethrower, false},
};

} // namespace

const Feature flamethrowerFeature = {.settings = settings, .frame = frame};
