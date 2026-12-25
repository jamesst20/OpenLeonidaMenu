#include "core/widget.hpp"

#include "ol/angle.hpp"

/* Sizes are in stage units at a scale of 100%, and distances count from the panel's right edge. */

namespace ol {

namespace {

constexpr uint32_t outlineColor = 0x29282F;
constexpr uint32_t offColor = 0x706F7B;

uint32_t mixChannel(uint32_t from, uint32_t to, uint32_t shift, float amount) {
    const auto a = static_cast<float>((from >> shift) & 0xFFU);
    const auto b = static_cast<float>((to >> shift) & 0xFFU);
    return static_cast<uint32_t>(a + ((b - a) * amount)) << shift;
}

/* The empty part of a slider: grey with some of the accent. */
uint32_t trackColor(uint32_t accent) {
    constexpr uint32_t grey = 0x363C34;
    constexpr float tint = 0.25F;
    return mixChannel(grey, accent, 16, tint) | mixChannel(grey, accent, 8, tint) | mixChannel(grey, accent, 0, tint);
}

} // namespace

/* `width` and `thickness` are negative for an arrow to the left. */
void RowPainter::drawArrow(int32_t row, float distance, float width, float height, float thickness) const {
    const float size = panel_.content;
    const float x = rightEdge(distance);
    const float y = middleOf(row);
    shape_.drawArrow(x + 2.0F, y + 2.0F, width * size, height * size, thickness * size, 0, 0.5);
    shape_.drawArrow(x, y, width * size, height * size, thickness * size, colors_.arrows, 1.0);
}

void RowPainter::drawOutline(const Box &box, float radius) const {
    const float edge = panel_.scale * 1.6F;
    shape_.drawRound(box.grown(edge), radius + edge, outlineColor);
}

void RowPainter::drawGradient(const Box &box, float radius, float turn) const {
    gradient_.place(box, turn);
    shape_.drawRound(box, radius, gradient_);
}

void RowPainter::drawSubmenuArrow(int32_t row) const {
    drawArrow(row, 18.4F, 16.8F, 23.5F, 6.45F);
}

void RowPainter::drawChoiceArrows(int32_t row) const {
    constexpr float width = 13.7F;
    constexpr float height = 24.5F;
    constexpr float thickness = 4.3F;
    drawArrow(row, 102.0F, -width, height, -thickness);
    drawArrow(row, 37.8F, width, height, thickness);
}

void RowPainter::drawSwitch(int32_t row, bool on) const {
    const float width = panel_.scale * 47.6F;
    const float height = panel_.content * 23.9F;
    const float radius = panel_.content * 9.0F;
    const Box box = {
        .x = rightEdge(17.0F) - width,
        .y = middleOf(row) - (height * 0.5F),
        .width = width,
        .height = height,
    };
    drawOutline(box, radius);
    if (on) {
        drawGradient(box, radius);
    } else {
        shape_.drawRound(box, radius, offColor);
    }
}

float RowPainter::drawChangedDot(int32_t row, float labelEnd) const {
    constexpr float gap = 12.0F;
    const float size = panel_.content * 12.0F;
    const Box dot = {
        .x = labelEnd + (panel_.scale * gap),
        .y = middleOf(row) - (size * 0.5F),
        .width = size,
        .height = size,
    };
    drawOutline(dot, size * 0.5F);
    shape_.drawRound(dot, size * 0.5F, colors_.accent);
    return dot.right();
}

void RowPainter::drawSlider(int32_t row, float labelEnd, float fill) const {
    constexpr float longest = 235.0F;
    constexpr float shortest = 100.0F;
    constexpr float gap = 14.0F;
    const float scale = panel_.scale;
    const float right = rightEdge(128.5F);
    const float height = panel_.content * 15.6F;
    const float radius = height * 0.5F;
    const float width = clamp(right - labelEnd - (scale * gap), scale * shortest, scale * longest);
    const Box box = {.x = right - width, .y = middleOf(row) - radius, .width = width, .height = height};
    drawOutline(box, radius);
    shape_.drawRound(box, radius, trackColor(colors_.accent));
    if (fill <= 0.0F) {
        return;
    }
    /* Only the left end is round, until the slider is full. */
    const float filled = fill * width < height ? height : fill * width;
    gradient_.place(box);
    shape_.drawRound({.x = box.x, .y = box.y, .width = filled, .height = height}, radius, gradient_);
    if (filled < width - radius) {
        const Box rest = {.x = box.x + radius, .y = box.y, .width = filled - radius, .height = height};
        shape_.drawRound(rest, 0.0F, gradient_);
    }
}

void RowPainter::drawHeadingLines(int32_t row, float textWidth) const {
    constexpr float padding = 16.0F;
    constexpr float gap = 18.0F;
    const float scale = panel_.scale;
    const float height = scale * 4.0F;
    const float left = panel_.frame.x + (scale * padding);
    const float right = rightEdge(padding);
    const float width = ((right - left - textWidth) * 0.5F) - (scale * gap);
    if (width <= 0.0F) {
        return;
    }
    const Box line = {.x = left, .y = middleOf(row) - (height * 0.5F), .width = width, .height = height};
    drawGradient(line, height * 0.5F);
    drawGradient(line.moved(right - width - left, 0.0F), height * 0.5F, pi);
}

void RowPainter::drawScrollbar(int32_t scroll, int32_t total) const {
    if (total <= panel_.rowCount) {
        return;
    }
    const float scale = panel_.scale;
    const float padding = scale * 6.0F;
    const auto rows = static_cast<float>(panel_.rowCount);
    const Box track = {
        .x = panel_.frame.right() + (scale * 15.3F),
        .y = panel_.firstRow.y + padding,
        .width = scale * 11.7F,
        .height = (rows * panel_.firstRow.height) - (2.0F * padding),
    };
    const float item = track.height / static_cast<float>(total);
    const Box thumb = {
        .x = track.x,
        .y = track.y + (item * static_cast<float>(scroll)),
        .width = track.width,
        .height = item * rows,
    };
    shape_.drawRound(track, track.width * 0.5F, 0, 0.6);
    drawGradient(thumb, thumb.width * 0.5F, pi * 0.5F);
}

} // namespace ol
