#include "common/screen_box.hpp"

#include "ol/box.hpp"

using namespace ol;

namespace {

void drawBar(float left, float top, float right, float bottom, uint32_t color) {
    constexpr int32_t wholeScreen = -1;
    constexpr int32_t alpha = 220;
    menu::natives::drawBar.call(wholeScreen, (left + right) * 0.5F, (top + bottom) * 0.5F, right - left, bottom - top,
                                0.0F, (color >> 16U) & 0xffU, (color >> 8U) & 0xffU, color & 0xffU, alpha);
}

} // namespace

bool ScreenBox::include(const Vec3 &place) {
    float at[2] = {}; // NOLINT(misc-const-correctness): the native writes the place
    if (!menu::natives::screenPosition.call<bool>(place, &at[0], &at[1])) {
        return false;
    }
    const auto [x, y] = at;
    left = x < left ? x : left;
    top = y < top ? y : top;
    right = x > right ? x : right;
    bottom = y > bottom ? y : bottom;
    return true;
}

void drawOutline(const ScreenBox &box, uint32_t color, float line) {
    const float across = line / stageWidth;
    const float down = line / stageHeight;
    drawBar(box.left, box.top, box.right, box.top + down, color);
    drawBar(box.left, box.bottom - down, box.right, box.bottom, color);
    drawBar(box.left, box.top, box.left + across, box.bottom, color);
    drawBar(box.right - across, box.top, box.right, box.bottom, color);
}

void writeBelow(const ScreenBox &box, const char *text, uint32_t color) {
    constexpr float width = 700.0F;
    constexpr float height = 52.0F;
    constexpr float gap = 4.0F;
    constexpr int32_t size = 30;
    const TextBox place = {
        .x = ((box.left + box.right) * 0.5F * stageWidth) - (width * 0.5F),
        .y = (box.bottom * stageHeight) + gap,
        .width = width,
        .height = height,
        .align = Align::Center,
    };
    const TextSpan spans[] = {{.text = text, .size = size, .color = color}};
    showOverlayText(place, spans);
}
