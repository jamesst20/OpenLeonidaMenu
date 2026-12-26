#pragma once

/* A place on the stage the game draws its user interface on, which is 3840 by 2160 on any TV. */

namespace ol {

inline constexpr float stageWidth = 3840.0F;
inline constexpr float stageHeight = 2160.0F;

struct Box {
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    [[nodiscard]] constexpr float right() const { return x + width; }
    [[nodiscard]] constexpr float bottom() const { return y + height; }

    /* Larger by this much on every side. */
    [[nodiscard]] constexpr Box grown(float edge) const {
        return {.x = x - edge, .y = y - edge, .width = width + (2.0F * edge), .height = height + (2.0F * edge)};
    }

    [[nodiscard]] constexpr Box moved(float right, float down) const {
        return {.x = x + right, .y = y + down, .width = width, .height = height};
    }
};

} // namespace ol
