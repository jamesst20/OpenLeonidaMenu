#pragma once

#include "ol/types.hpp"

namespace ol {

/* From 0 to one less than the count. */
int32_t randomBelow(int32_t count);
float randomBetween(float min, float max);

/* A point on the ground plane around another one, within these distances. */
Vec3 randomAround(const Vec3 &center, float nearest, float farthest);

} // namespace ol
