#pragma once

#include "ol/entity.hpp"
#include "ol/hash.hpp"

namespace ol {

struct Particle {
    uint32_t effect;
    uint32_t file; /* the game file it is in */

    static constexpr Particle named(const char *effect, const char *file) {
        return {.effect = textKeyOf(effect), .file = textKeyOf(file)};
    }
};

struct ParticlePlacing {
    Vec3 offset;
    Vec3 rotation; /* degrees */
};

/* For a choice: "Natural" first, "Rainbow" last. */
extern const char *const particleColors[];

/* Loads the file. Returns false until it is there. */
bool loadParticles(uint32_t file);

/* The part of a person or vehicle with this name, or -1. */
int32_t boneOf(const Entity &entity, uint32_t name);

/* On an entity. `bone` is 0 for its middle. The file must be loaded. */
void burstParticle(const Particle &particle, const Entity &entity, uint32_t bone, float scale);

/* At a position. The rotation is in radians. */
void burstParticleAt(const Particle &particle, const Vec3 &position, float scale, const Vec3 &rotation = {});

/* Leaves an effect that goes on at a position. Returns its number, or 0. */
int32_t placeParticle(const Particle &particle, const Vec3 &position, float scale, int32_t color);
void stopParticle(int32_t number);

/* An effect that goes on, on some parts of an entity. */
class ParticleLoop {
  public:
    static constexpr int32_t mostBones = 4;

    constexpr ParticleLoop() = default;

    /* The parts, or its middle when it has none of them. */
    explicit constexpr ParticleLoop(List<const uint32_t> bones, ParticlePlacing otherwise = {})
        : bones_(bones), otherwise_(otherwise) {}

    /* Call every frame. `particle` is nullptr to have no effect. */
    void update(const Particle *particle, const Entity &entity, float scale, int32_t color);

  private:
    void start();
    void stop();
    [[nodiscard]] bool isRunning() const;

    List<const uint32_t> bones_;
    ParticlePlacing otherwise_;
    Particle shown_ = {};
    Entity entity_;
    float scale_ = 0.0F;
    int32_t color_ = 0;
    int32_t numbers_[mostBones] = {};
};

inline constexpr auto particleNeeds =
    listOf<natives::particlesLoaded, natives::particlesLoad, natives::particlesUse, natives::particleStart,
           natives::particleLoop, natives::particleStop, natives::particleExists, natives::entityBone>;

} // namespace ol
