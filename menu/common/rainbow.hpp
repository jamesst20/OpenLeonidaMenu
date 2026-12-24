#pragma once

#include "ol/ol.hpp"

/* Red, green or blue (0 to 2) of a colour that goes around the rainbow, from 0 to 1. Each part rises and falls one
 * third of the way behind the one before it, and `partFrames` is how long it rises. */
inline float rainbow(uint32_t part, uint32_t partFrames) {
    const uint32_t frame = (ol::frameNumber() + (part * partFrames)) % (3 * partFrames);
    const float way = static_cast<float>(frame) / static_cast<float>(partFrames);
    if (way >= 2.0F) {
        return 0.0F;
    }
    return way > 1.0F ? 2.0F - way : way;
}
