#include "common/screen_box.hpp"

#include "ol/box.hpp"

using namespace ol;

namespace {

/* The angle is counterclockwise. */
void drawBar(const ScreenPoint &middle, float width, float height, float angle, uint32_t color) {
    constexpr int32_t wholeScreen = -1;
    constexpr int32_t alpha = 220;
    menu::natives::drawBar.call(wholeScreen, middle.x, middle.y, width, height, angle, (color >> 16U) & 0xffU,
                                (color >> 8U) & 0xffU, color & 0xffU, alpha);
}

void drawBar(float left, float top, float right, float bottom, uint32_t color) {
    drawBar({.x = (left + right) * 0.5F, .y = (top + bottom) * 0.5F}, right - left, bottom - top, 0.0F, color);
}

} // namespace

// NOLINTNEXTLINE(misc-const-correctness): the native writes the place
bool findPoint(const Vec3 &place, ScreenPoint &point) {
    return menu::natives::screenPosition.call<bool>(place, &point.x, &point.y);
}

bool ScreenBox::include(const Vec3 &place) {
    ScreenPoint point;
    if (!findPoint(place, point)) {
        return false;
    }
    const auto [x, y] = point;
    left = x < left ? x : left;
    top = y < top ? y : top;
    right = x > right ? x : right;
    bottom = y > bottom ? y : bottom;
    return true;
}

/* The game turns a bar while the screen is still a square of 1 by 1, and only then makes it as wide as it is. */
void drawLine(const ScreenPoint &from, const ScreenPoint &to, uint32_t color, float line) {
    const Vec3 onSquare = {.x = to.x - from.x, .y = to.y - from.y};
    const Vec3 onStage = {.x = onSquare.x * stageWidth, .y = onSquare.y * stageHeight};
    const float length = onSquare.length();
    if (length <= 0.0F) {
        return;
    }
    const float thickness = line * onStage.length() / (length * stageWidth * stageHeight);
    const ScreenPoint middle = {.x = (from.x + to.x) * 0.5F, .y = (from.y + to.y) * 0.5F};
    drawBar(middle, length, thickness, headingOf(onSquare.y, onSquare.x), color);
}

void drawDot(const ScreenPoint &middle, float size, uint32_t color) {
    drawBar(middle, size / stageWidth, size / stageHeight, 0.0F, color);
}

void drawCircle(const ScreenPoint &middle, float radius, uint32_t color, float line) {
    constexpr int32_t corners = 12;
    const float across = radius * stageHeight / stageWidth;
    ScreenPoint last = {.x = middle.x + across, .y = middle.y};
    for (int32_t i = 1; i <= corners; i++) {
        const float angle = fullTurn * static_cast<float>(i) / static_cast<float>(corners);
        const ScreenPoint next = {.x = middle.x + (cos(angle) * across), .y = middle.y + (sin(angle) * radius)};
        drawLine(last, next, color, line);
        last = next;
    }
}

void drawBlock(const ScreenBox &box, uint32_t color) {
    drawBar(box.left, box.top, box.right, box.bottom, color);
}

void drawOutline(const ScreenBox &box, uint32_t color, float line) {
    const float across = line / stageWidth;
    const float down = line / stageHeight;
    drawBar(box.left, box.top, box.right, box.top + down, color);
    drawBar(box.left, box.bottom - down, box.right, box.bottom, color);
    drawBar(box.left, box.top, box.left + across, box.bottom, color);
    drawBar(box.right - across, box.top, box.right, box.bottom, color);
}

void drawMeter(const ScreenBox &box, float part, uint32_t color) {
    constexpr uint32_t empty = 0x202020;
    constexpr float width = 10.0F / stageWidth;
    constexpr float gap = 6.0F / stageWidth;
    const float right = box.left - gap;
    const float height = box.bottom - box.top;
    drawBar(right - width, box.top, right, box.bottom - (height * part), empty);
    drawBar(right - width, box.bottom - (height * part), right, box.bottom, color);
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
