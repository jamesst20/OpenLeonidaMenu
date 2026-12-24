# Particles

`particles.hpp`

Effects such as sparks, smoke and fire. An effect has a name and is in a file, which must be loaded first:

```cpp
constexpr Particle firework = Particle::named("exp_grd_firework", "exp_core");

bool sparkles;

void sparkle() {
    if (sparkles && loadParticles(firework.file)) {
        burstParticleAt(firework, Player::current().position(), 0.5F);
    }
}

const Feature sparkleFeature = {.init = [] { Scheduler::every({.seconds = 1.0F}, sparkle); }};

constexpr Item items[] = {
    Toggle("Sparkles", sparkles).needs(needs<particleNeeds, natives::particleStartAt>),
};
```

`loadParticles` returns false until the file is there, so call it again.

| | |
|---|---|
| `burstParticle(particle, entity, bone, scale)` | once, on an entity |
| `burstParticleAt(particle, place, scale)` | once, at a place |
| `placeParticle(...)`, `stopParticle(number)` | goes on at a place, until you stop it |
| `ParticleLoop` | goes on, on some parts of an entity |

A `ParticleLoop` moves along with somebody. Update it in every frame:

```cpp
constexpr Particle sparks = Particle::named("ent_sht_electric_sparks", "ent_core");

bool isElectric;
ParticleLoop loop;

const Feature electricFeature = {
    .frame = [] { loop.update(isElectric ? &sparks : nullptr, Player::current(), 1.0F, 0); },
};
```
