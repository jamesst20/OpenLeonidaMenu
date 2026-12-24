#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

/* What the ground and the water do to what moves. Entity has the movements themselves. */

namespace ol {

inline constexpr float gravity = 9.81F;

/* How high the ground or water below a place is. Returns false where the world is not loaded. */
bool surfaceBelow(const Vec3 &position, float &height);

/* The place on the ground at the end of a way, which goes up and down with the ground, such as on a hill. High in the
 * air it is just the end of the way. */
Vec3 alongGround(const Vec3 &from, const Vec3 &way);

} // namespace ol
