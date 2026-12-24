#pragma once

#include "ol/entity.hpp"

namespace ol {

/* What a ray can meet. */
enum class RayKind : int32_t {
    World = 0x1,
    Solid = 0x13,      /* the world, vehicles and objects */
    Everything = 0x1f, /* people too */
};

struct RayEnd {
    bool hit = false;
    Vec3 position; /* where the way ends */
    Entity entity; /* empty for the world */
};

/* Follows a straight line until it meets something. Returns false when the game gave no answer. */
bool castRay(const Vec3 &from, const Vec3 &to, RayKind kind, const Entity &ignored, RayEnd &out);

/* What the camera looks at, at most this many metres away. */
bool cameraRay(float reach, RayEnd &out);

inline constexpr auto rayNeeds = listOf<natives::rayStart, natives::rayResult>;
inline constexpr auto cameraRayNeeds = listOf<rayNeeds, natives::cameraPosition, addresses::cameraForward>;

} // namespace ol
