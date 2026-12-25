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
constexpr float hintsHeight = 58.0F;
constexpr float stripGap = 8.0F;        /* between the panel and what stands above or under it */
constexpr int32_t categoriesShare = 60; /* percent of the width of the page */
constexpr int32_t categoriesGap = 14;
constexpr int32_t cardWidth = 520;
constexpr int32_t cardGap = 42;
constexpr int32_t fullRow = 56; /* lowest row that fits text and icons at full size */

/* Rounds halves down, so the default header is exactly as high as its image. */
int32_t scaled(const Theme &theme, int32_t size) {
    return ((size * theme.scale) + 49) / 100;
}

/* 0 for one that is switched off. */
int32_t headerOf(const Theme &theme) {
    return theme.showsHeader ? scaled(theme, theme.header) : 0;
}

int32_t footerOf(const Theme &theme) {
    return theme.showsFooter ? scaled(theme, footerHeight) : 0;
}

bool hasCategories(const Theme &theme) {
    return theme.style == static_cast<int32_t>(MenuStyle::Categories);
}

bool hasHintsInside(const Theme &theme) {
    return hasCategories(theme) && theme.hints == static_cast<int32_t>(HintPlace::UnderMenu);
}

/* Beside the categories, which have the picture, the page starts with its title bar. */
int32_t pageHeaderOf(const Theme &theme) {
    return hasCategories(theme) ? 0 : headerOf(theme);
}

/* The footer beside the categories is for the hints. */
int32_t pageFooterOf(const Theme &theme) {
    if (!hasCategories(theme)) {
        return footerOf(theme);
    }
    return hasHintsInside(theme) ? scaled(theme, footerHeight) : 0;
}

int32_t heightOf(const Theme &theme, int32_t rowCount, int32_t header, int32_t footer) {
    return header + ((rowCount + 1) * scaled(theme, theme.row)) + footer;
}

/* Of the panel with the header, which is the highest one. */
int32_t menuHeight(const Theme &theme, int32_t rowCount) {
    return heightOf(theme, rowCount, headerOf(theme), footerOf(theme));
}

int32_t categoriesWidth(const Theme &theme) {
    return scaled(theme, theme.width * categoriesShare / 100);
}

/* From the left edge of the menu to the page. */
int32_t besidePage(const Theme &theme) {
    return hasCategories(theme) ? categoriesWidth(theme) + scaled(theme, categoriesGap) : 0;
}

int32_t menuWidth(const Theme &theme) {
    return besidePage(theme) + scaled(theme, theme.width);
}

/* Of the left edge of the menu. */
int32_t anchorX(const Theme &theme) {
    const int32_t width = menuWidth(theme);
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
    const int32_t space = safeBottom - top - menuHeight(theme, 0);
    return clamp(space / scaled(theme, theme.row), 1, theme.rows);
}

int32_t Panel::rowsBeside(const Theme &theme, int32_t categoryRows) {
    const int32_t space =
        menuHeight(theme, categoryRows) - heightOf(theme, 0, pageHeaderOf(theme), pageFooterOf(theme));
    return clamp(space / scaled(theme, theme.row), 1, mostRows);
}

/* It is put where at least one row fits. fittingRows() keeps the others on the screen. */
Panel::Panel(const Theme &theme, int32_t rowCount)
    : hintsInside(hasHintsInside(theme)), radius(static_cast<float>(scaled(theme, theme.radius))),
      scale(static_cast<float>(theme.scale) / 100.0F), content(scale), rowCount(rowCount) {
    const int32_t headerSize = pageHeaderOf(theme);
    const int32_t footerSize = pageFooterOf(theme);
    left = static_cast<float>(clamp(anchorX(theme) + theme.offsetX, safeLeft, safeRight - menuWidth(theme)));
    frame = {
        .x = left + static_cast<float>(besidePage(theme)),
        .y = static_cast<float>(clamp(anchorTop + theme.offsetY, safeTop, safeBottom - menuHeight(theme, 1))),
        .width = static_cast<float>(scaled(theme, theme.width)),
        .height = static_cast<float>(heightOf(theme, rowCount, headerSize, footerSize)),
    };
    divide(theme, headerSize, footerSize);
    hints = {
        .x = frame.x,
        .y = frame.bottom() + (scale * stripGap),
        .width = frame.width,
        .height = scale * hintsHeight,
    };
    if (hintsInside) {
        hints = footer;
    } else if (theme.hints == static_cast<int32_t>(HintPlace::ScreenBottom)) {
        hints.x = static_cast<float>(safeLeft);
        hints.y = static_cast<float>(safeBottom);
        hints.width = static_cast<float>(safeRight - safeLeft);
    }
    if (theme.row < fullRow) {
        content *= static_cast<float>(theme.row) / static_cast<float>(fullRow);
    }
}

Panel Panel::ofCategories(const Theme &theme, const Panel &page, int32_t rowCount) {
    const int32_t headerSize = headerOf(theme);
    const int32_t footerSize = footerOf(theme);
    Panel panel = page;
    panel.rowCount = rowCount;
    panel.frame.x = page.left;
    panel.frame.width = static_cast<float>(categoriesWidth(theme));
    panel.frame.height = static_cast<float>(heightOf(theme, rowCount, headerSize, footerSize));
    panel.divide(theme, headerSize, footerSize);
    return panel;
}

/* The highest strip decides, so that going to a row with a shorter text does not move it to the other side. */
Box Panel::strip(const Theme &theme, float height, float highest) const {
    const float gap = scale * stripGap;
    const auto place = static_cast<HintPlace>(theme.hints);
    const float menuBottom = place == HintPlace::UnderMenu && !hintsInside ? hints.bottom() : frame.bottom();
    const float lowest = static_cast<float>(safeBottom) - (place == HintPlace::ScreenBottom ? gap : 0.0F);
    Box strip = {.x = frame.x, .y = menuBottom + gap, .width = frame.width, .height = height};
    if (strip.y + highest <= lowest) {
        return strip;
    }
    strip.y = frame.y - gap - height;
    if (frame.y - gap - highest < static_cast<float>(safeTop)) {
        strip.height = 0.0F;
    }
    return strip;
}

/* Puts the parts into the frame. */
void Panel::divide(const Theme &theme, int32_t headerHeight, int32_t footerHeight) {
    const auto rowHeight = static_cast<float>(scaled(theme, theme.row));
    header = frame;
    header.height = static_cast<float>(headerHeight);
    titleBar = below(header, rowHeight);
    firstRow = below(titleBar, rowHeight);
    footer = frame;
    footer.height = static_cast<float>(footerHeight);
    footer.y = frame.bottom() - footer.height;
}

Card::Card(const Theme &theme, const Panel &panel) {
    const auto gap = static_cast<float>(scaled(theme, cardGap));
    const auto width = static_cast<float>(scaled(theme, cardWidth));
    const float pictureHeight = width * 0.5F;
    const auto captionHeight = static_cast<float>(scaled(theme, footerHeight));
    const float height = panel.titleBar.height + pictureHeight + captionHeight;
    const float lowest = static_cast<float>(safeBottom) - height;
    frame = {
        .x = panel.left - gap - width,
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
    caption = below(picture, captionHeight);
}

void fitOffsets(Theme &theme) {
    const Panel panel(theme, 1);
    theme.offsetX = static_cast<int32_t>(panel.left) - anchorX(theme);
    theme.offsetY = static_cast<int32_t>(panel.frame.y) - anchorTop;
}

} // namespace ol
