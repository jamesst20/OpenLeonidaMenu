#include "ol/particles.hpp"

#include "ol/entity.hpp"
#include "ol/game.hpp"

namespace ol {

const char *const particleColors[] = {"Natural", "Red", "Green", "Blue", "Purple", "Gold", "Rainbow", nullptr};

namespace {

constexpr int32_t noBone = -1;

/* The colors between "Natural" and "Rainbow". */
constexpr float shades[][3] = {
    {1.0F, 0.1F, 0.1F}, {0.1F, 1.0F, 0.2F}, {0.2F, 0.4F, 1.0F}, {0.7F, 0.2F, 1.0F}, {1.0F, 0.75F, 0.1F},
};
constexpr int32_t rainbow = count(shades) + 1;

/* These natives answer with more than a bool, which is in the lowest bit. */
bool ask(NativeId native, uint32_t number) {
    return (native.call<uint64_t>(number) & 1U) != 0;
}

int32_t start(NativeId native, const Particle &particle, const Entity &entity, int32_t bone,
              const ParticlePlacing &placing, float scale) {
    natives::particlesUse.call(particle.file);
    return native.call<int32_t>(particle.effect, entity, bone, placing.offset, placing.rotation, scale, 0, 0, 0, 0, 0);
}

int32_t startAt(NativeId native, const Particle &particle, const Vec3 &position, const Vec3 &rotation, float scale) {
    natives::particlesUse.call(particle.file);
    return native.call<int32_t>(particle.effect, position, rotation, scale, 0, 0, 0, 0, 0);
}

/* Goes from 1 to 0 and back in two of the three parts of the rainbow. */
float rainbowShade(uint32_t part) {
    constexpr uint32_t partFrames = 60;
    const uint32_t frame = (frameNumber() + (part * partFrames)) % (3 * partFrames);
    const float way = static_cast<float>(frame) / static_cast<float>(partFrames);
    if (way >= 2.0F) {
        return 0.0F;
    }
    return way > 1.0F ? 2.0F - way : way;
}

void paint(int32_t number, int32_t color) {
    if (number <= 0 || color <= 0) {
        return;
    }
    if (color >= rainbow) {
        natives::particleColor.call(number, rainbowShade(0), rainbowShade(1), rainbowShade(2), false);
        return;
    }
    const auto &[red, green, blue] = shades[color - 1];
    natives::particleColor.call(number, red, green, blue, false);
}

} // namespace

bool loadParticles(uint32_t file) {
    if (ask(natives::particlesLoaded, file)) {
        return true;
    }
    natives::particlesLoad.call(file);
    return false;
}

int32_t boneOf(const Entity &entity, uint32_t name) {
    return natives::entityBone.isKnown() ? natives::entityBone.call<int32_t>(entity, name) : noBone;
}

void burstParticle(const Particle &particle, const Entity &entity, uint32_t bone, float scale) {
    start(natives::particleStart, particle, entity, bone == 0 ? noBone : boneOf(entity, bone), {}, scale);
}

void burstParticleAt(const Particle &particle, const Vec3 &position, float scale, const Vec3 &rotation) {
    startAt(natives::particleStartAt, particle, position, rotation, scale);
}

int32_t placeParticle(const Particle &particle, const Vec3 &position, float scale, int32_t color) {
    const int32_t number = startAt(natives::particlePlace, particle, position, {}, scale);
    paint(number, color);
    return number;
}

void stopParticle(int32_t number) {
    if (number > 0) {
        natives::particleStop.call(number);
    }
}

void ParticleLoop::stop() {
    for (int32_t &number : numbers_) {
        stopParticle(number);
        number = 0;
    }
    entity_ = {};
}

void ParticleLoop::start() {
    bool any = false;
    for (int32_t i = 0; i < bones_.size() && i < mostBones; i++) {
        const int32_t bone = boneOf(entity_, bones_[i]);
        if (bone != noBone) {
            numbers_[i] = ol::start(natives::particleLoop, shown_, entity_, bone, {}, scale_);
            any = true;
        }
    }
    if (!any) {
        numbers_[0] = ol::start(natives::particleLoop, shown_, entity_, noBone, otherwise_, scale_);
    }
}

bool ParticleLoop::isRunning() const {
    for (const int32_t number : numbers_) {
        if (number > 0) {
            return ask(natives::particleExists, static_cast<uint32_t>(number));
        }
    }
    return false;
}

void ParticleLoop::update(const Particle *particle, const Entity &entity, float scale, int32_t color) {
    constexpr uint32_t checkFrames = 30;
    constexpr uint32_t paintFrames = 6;
    const uint32_t now = frameNumber();
    const bool wanted = particle && entity;
    const bool same =
        wanted && particle->effect == shown_.effect && entity == entity_ && scale == scale_ && color == color_;
    if (entity_ && (!same || (now % checkFrames == 0 && !isRunning()))) {
        stop();
    }
    if (wanted && !entity_ && loadParticles(particle->file)) {
        shown_ = *particle;
        entity_ = entity;
        scale_ = scale;
        color_ = color;
        start();
    }
    if (entity_ && now % paintFrames == 0) {
        for (const int32_t number : numbers_) {
            paint(number, color);
        }
    }
}

} // namespace ol
