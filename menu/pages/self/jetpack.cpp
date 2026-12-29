#include "self/self.hpp"

using namespace ol;

namespace {

bool isFlying;

/* Two flames on the back that point down. */
constexpr ParticlePlacing leftNozzle = {.offset = {.x = -0.13F, .y = -0.22F, .z = 0.1F}, .rotation = {.x = -90.0F}};
constexpr ParticlePlacing rightNozzle = {.offset = {.x = 0.13F, .y = -0.22F, .z = 0.1F}, .rotation = {.x = -90.0F}};

ParticleLoop leftFlame({}, leftNozzle);
ParticleLoop rightFlame({}, rightNozzle);

void frame() {
    constexpr Particle flame = Particle::named("veh_plane_afterburner", "veh_core");
    constexpr float size = 0.6F;
    const Player player = Player::current();
    if (!player) {
        return;
    }
    isFlying = isFlying && jetpack;
    const Particle *const shown = isFlying ? &flame : nullptr;
    leftFlame.update(shown, player, size, 0);
    rightFlame.update(shown, player, size, 0);
}

} // namespace

bool jetpack;

bool isJetpackFlying(const Player &player) {
    constexpr float standing = 1.6F; /* metres from the middle of the body to the ground */
    const bool canFly = jetpack && !player.vehicle();
    if (canFly) {
        hideButtons(buttons::r1); /* already for the take-off */
    }
    const bool isUp = isFlying && player.height() >= standing;
    isFlying = canFly && (isUp || padInput().isHeld(buttons::r1));
    return isFlying;
}

const Feature jetpackFeature = {.init = [] { isFlying = false; }, .frame = frame};
