#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

namespace ol {

/* What the game calls some of its explosions. */
enum class ExplosionKind : int32_t {
    Grenade = 0,
    Molotov = 2,
    Plane = 7,
    Firework = 21,
    Lightning = 33,
    Rocket = 38,
};

/* All of them, for a choice. The first name is "Off". */
extern const char *const explosionNames[];
ExplosionKind chosenExplosion(int32_t choice);

/* Caused by the player. */
void explodeAt(const Vec3 &position, ExplosionKind kind, float damage);

/* Caused by nobody, so the police do not come. */
void explodeByNobodyAt(const Vec3 &position, ExplosionKind kind, float damage);

/* Knocks people nearby over. Nothing to see or hear, and almost no harm. */
void knockOverAt(const Vec3 &position);

} // namespace ol
