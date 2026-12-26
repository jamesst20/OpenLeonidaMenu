#include "ol/random.hpp"

#include "ol/game.hpp"

namespace ol {

namespace {

uint32_t next() {
    static uint32_t state = 0x9e3779b9;
    state ^= state << 13U;
    state ^= state >> 17U;
    state ^= state << 5U;
    return state + (frameNumber() * 2654435761U);
}

} // namespace

int32_t randomBelow(int32_t count) {
    return static_cast<int32_t>((next() >> 4U) % static_cast<uint32_t>(count));
}

float randomBetween(float min, float max) {
    constexpr int32_t steps = 65536;
    return min + ((max - min) * static_cast<float>(randomBelow(steps)) / static_cast<float>(steps));
}

Vec3 randomAround(const Vec3 &center, float nearest, float farthest) {
    Vec3 direction;
    while (direction.length() < 0.1F || direction.length() > 1.0F) {
        direction = {.x = randomBetween(-1.0F, 1.0F), .y = randomBetween(-1.0F, 1.0F)};
    }
    return center + (direction * (randomBetween(nearest, farthest) / direction.length()));
}

} // namespace ol
