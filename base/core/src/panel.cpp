#include "core/panel.hpp"

namespace ol {

namespace {

/* The game's safe area. */
constexpr int32_t safeLeft = 192;
constexpr int32_t safeRight = 3648;
constexpr int32_t safeTop = 108;
constexpr int32_t safeBottom = 2052;

/* Panel edges at zero offset. */
constexpr int32_t anchorLeft = 231;
constexpr int32_t anchorRight = 3609;
constexpr int32_t anchorTop = 367;

constexpr int32_t footerHeight = 65;
constexpr int32_t cardWidth = 520;
constexpr int32_t cardGap = 42;
constexpr int32_t fullRow = 56; /* lowest row that fits text and icons at full size */

/* Rounds halves down, so the default header is exactly as high as its image. */
int32_t scaled(const Theme &theme, int32_t size) {
    return ((size * theme.scale) + 49) / 100;
}

/* The panel's height without its rows. */
int32_t heightAroundRows(const Theme &theme) {
    return scaled(theme, theme.header) + scaled(theme, theme.row) + scaled(theme, footerHeight);
}

int32_t anchorX(const Theme &theme, int32_t width) {
    switch (static_cast<Anchor>(theme.anchor)) {
    case Anchor::Left:
        return anchorLeft;
    case Anchor::Centre:
        return (static_cast<int32_t>(stageWidth) - width) / 2;
    default:
        return anchorRight - width;
    }
}

/* The part of a box below another one. */
Box below(const Box &box, float height) {
    return {.x = box.x, .y = box.bottom(), .width = box.width, .height = height};
}

} // namespace

int32_t Panel::fittingRows(const Theme &theme) {
    const int32_t wanted = anchorTop + theme.offsetY;
    const int32_t top = wanted < safeTop ? safeTop : wanted;
    const int32_t space = safeBottom - top - heightAroundRows(theme);
    return clamp(space / scaled(theme, theme.row), 1, theme.rows);
}

Panel::Panel(const Theme &theme, int32_t rowCount)
    : radius(static_cast<float>(scaled(theme, theme.radius))), scale(static_cast<float>(theme.scale) / 100.0F),
      content(scale), rowCount(rowCount) {
    const int32_t width = scaled(theme, theme.width);
    const int32_t height = heightAroundRows(theme) + (rowCount * scaled(theme, theme.row));
    const auto rowHeight = static_cast<float>(scaled(theme, theme.row));
    frame = {
        .x = static_cast<float>(clamp(anchorX(theme, width) + theme.offsetX, safeLeft, safeRight - width)),
        .y = static_cast<float>(clamp(anchorTop + theme.offsetY, safeTop, safeBottom - height)),
        .width = static_cast<float>(width),
        .height = static_cast<float>(height),
    };
    header = frame;
    header.height = static_cast<float>(scaled(theme, theme.header));
    titleBar = below(header, rowHeight);
    firstRow = below(titleBar, rowHeight);
    footer = frame;
    footer.height = static_cast<float>(scaled(theme, footerHeight));
    footer.y = frame.bottom() - footer.height;
    if (theme.row < fullRow) {
        content *= static_cast<float>(theme.row) / static_cast<float>(fullRow);
    }
}

Card::Card(const Theme &theme, const Panel &panel) {
    const auto gap = static_cast<float>(scaled(theme, cardGap));
    const auto width = static_cast<float>(scaled(theme, cardWidth));
    const float pictureHeight = width * 0.5F;
    const float height = panel.titleBar.height + pictureHeight + panel.footer.height;
    const float lowest = static_cast<float>(safeBottom) - height;
    frame = {
        .x = panel.frame.x - gap - width,
        .y = panel.frame.y < lowest ? panel.frame.y : lowest,
        .width = width,
        .height = height,
    };
    if (frame.x < static_cast<float>(safeLeft)) {
        frame.x = panel.frame.right() + gap;
    }
    title = frame;
    title.height = panel.titleBar.height;
    picture = below(title, pictureHeight);
    caption = below(picture, panel.footer.height);
}

void fitOffsets(Theme &theme) {
    const Panel panel(theme, 1);
    theme.offsetX = static_cast<int32_t>(panel.frame.x) - anchorX(theme, static_cast<int32_t>(panel.frame.width));
    theme.offsetY = static_cast<int32_t>(panel.frame.y) - anchorTop;
}

} // namespace ol
