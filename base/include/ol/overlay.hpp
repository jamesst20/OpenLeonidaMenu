#pragma once

#include "ol/types.hpp"

/* Text on the screen outside the menu. Positions are on a stage of 3840 by 2160, on any TV. */

namespace ol {

enum class Align : uint8_t { Left, Center, Right };

struct TextBox {
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
    Align align = Align::Left;
};

/* A piece of a line with its own size and color (0xRRGGBB). */
struct TextSpan {
    const char *text = "";
    int32_t size = 0;
    uint32_t color = 0;
};

inline constexpr int32_t mostOverlayLines = 16;

/* Shows one line of text during this frame. Call it again every frame, from a feature's `frame`
 * hook, for as long as it should stay. Returns false when all lines are taken or it is too long. */
bool showOverlayText(const TextBox &box, List<const TextSpan> spans);

} // namespace ol
