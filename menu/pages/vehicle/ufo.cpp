#include "vehicle/ufo.hpp"

#include "common/sound_volume.hpp"

using namespace ol;

bool ufoOn;

namespace {

constexpr uint64_t saucerModel = 0x0fe0916fd0a26a71;

/* The helicopter comes first, as the saucer is put around it. */
enum class Step : uint8_t { None, Helicopter, Saucer, Flying };

Step step;
Vehicle helicopter;
bool isOwn;   /* the player had it before */
Shell saucer; /* around the helicopter */

/* The game cannot silence a single helicopter. */
SoundVolume helicopterSounds[] = {SoundVolume("vehicles_helis"), SoundVolume("vehicles_helis_rotor")};

/* The helicopter looks like one again. It stays when it was there before or when the player is in it. */
void end() {
    for (SoundVolume &sounds : helicopterSounds) {
        sounds.reset();
    }
    saucer.takeOff();
    if (!isOwn) {
        helicopter.remove();
    }
    helicopter = {};
    step = Step::None;
    ufoOn = false;
}

void saucerCame(const Entity &prop) {
    if (!prop) {
        showProblem("The UFO did not load. Try again.");
        end();
    } else if (!ufoOn || !helicopter) {
        prop.remove();
        end();
    } else {
        const Bounds bounds = propBounds(prop);
        saucer.put(prop, helicopter, {.offset = (bounds.min + bounds.max) * -0.5F});
        step = Step::Flying;
        for (SoundVolume &sounds : helicopterSounds) {
            sounds.set(0.0F);
        }
    }
}

void helicopterCame(const Vehicle &vehicle, VehicleResult /*result*/) {
    helicopter = vehicle;
    if (!vehicle) {
        showProblem("The UFO did not load. Try again.");
        end();
    } else if (!ufoOn) {
        end();
    } else {
        Player::current().enter(vehicle);
        step = Step::Saucer;
    }
}

bool isHelicopter(const Vehicle &vehicle) {
    const VehicleInfo *const info = vehicle ? infoOf(static_cast<VehicleModel>(vehicle.model())) : nullptr;
    return info && info->kind == VehicleKind::Helicopter;
}

void askForHelicopter() {
    constexpr float distance = 8.0F; /* metres */
    const Player player = Player::current();
    isOwn = isHelicopter(player.vehicle());
    if (isOwn) {
        helicopter = player.vehicle();
        step = Step::Saucer;
        return;
    }
    const Vec3 forward = player.forward().horizontal();
    const VehicleRequest request = {
        .model = VehicleModel::Buzzard,
        .position = player.position() + (forward * distance),
        .forward = forward,
        .seenFrom = player.position(),
    };
    if (requestVehicle(request, helicopterCame)) {
        step = Step::Helicopter;
    }
}

/* Waits above, where it touches nothing. */
void askForSaucer() {
    constexpr Vec3 above = {.z = 30.0F}; /* metres */
    requestProp({.model = saucerModel, .position = helicopter.position() + above, .forward = helicopter.forward()},
                saucerCame);
}

void frame() {
    if (ufoOn && step == Step::None) {
        askForHelicopter();
    } else if (step == Step::Saucer && helicopter) {
        askForSaucer();
    } else if ((step == Step::Saucer || step == Step::Flying) && !helicopter) {
        end();
    }
}

void reset() {
    step = Step::None;
    helicopter = {};
    saucer.forget();
}

} // namespace

void switchUfo(const Item & /*item*/) {
    if (!ufoOn && step == Step::Flying) {
        end();
    }
}

const Feature ufoFeature = {.init = reset, .frame = frame};
