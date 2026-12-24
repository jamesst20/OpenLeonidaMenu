#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

/* What the ground and the water do to what moves. Entity has the movements themselves. */

namespace ol {

inline constexpr float gravity = 9.81F;

/* How high the ground or water below a place is. Returns false where the world is not loaded. */
bool surfaceBelow(const Vec3 &position, float &height);

} // namespace ol
