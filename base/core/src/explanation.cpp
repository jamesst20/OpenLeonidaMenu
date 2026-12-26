#include "core/explanation.hpp"

#include "core/html.hpp"

namespace ol {

namespace {

/* In stage units at a scale of 100%. */
constexpr float textSize = 28.0F;
constexpr float paddingSide = 20.0F;
constexpr float paddingTop = 6.0F;

/* Of the font size. */
constexpr float lineHeight = 1.3F;
constexpr float fieldHeight = 1.45F; /* what the engine needs for a line of text */

constexpr float stripHeight(float size, int32_t lines, float scale) {
    return (static_cast<float>(lines) * size * lineHeight) + (2.0F * scale * paddingTop);
}

} // namespace

bool ExplanationText::create(const gfx::Object &menu, const gfx::TextShadow &shadow) {
    for (gfx::Text &line : lines_) {
        if (!line.create(menu, shadow)) {
            return false;
        }
    }
    return true;
}

/* The height of the box is the same for all lines. */
void ExplanationText::placeLine(int32_t index, const char *text, Box box, uint32_t color) const {
    box.height = static_cast<float>(size_) * fieldHeight;
    const TextSpan span = {.text = text, .size = size_, .color = color, .font = fit_.font};
    char html[htmlCapacity];
    TextWriter out(html);
    writeHtmlLine(out, Align::Left, {&span, 1});
    lines_[index].place(html, box);
}

/* The first line measures the texts, which then get their real place in the same render. */
bool ExplanationText::fits(const char *text) const {
    placeLine(0, text, {.width = fit_.room}, 0);
    return lines_[0].textWidth() <= fit_.room;
}

/* Fills the first line with as many words as it has room for. Returns whether the others fit on the second one. */
bool ExplanationText::divideAt(float size) {
    size_ = static_cast<int32_t>(size);
    second_ = nullptr;
    TextWriter(first_).append(text_);
    if (fits(first_)) {
        return true;
    }
    for (size_t end = textLength(text_); end > 0; end--) {
        if (text_[end] != ' ') {
            continue;
        }
        first_[end] = '\0';
        if (fits(first_)) {
            second_ = &text_[end + 1];
            return fits(second_);
        }
    }
    TextWriter(first_).append(text_);
    return false;
}

void ExplanationText::divide(const char *text) {
    constexpr float smaller = 0.92F;
    constexpr float smallest = 0.6F; /* of the size it would like to have */
    TextWriter(text_).append(text);
    float size = fit_.size;
    while (!divideAt(size) && size * smaller >= fit_.size * smallest) {
        size *= smaller;
    }
}

Box ExplanationText::show(const char *text, const Panel &panel, const Theme &theme) {
    const float padding = panel.scale * paddingSide;
    const Fit fit = {
        .room = panel.frame.width - (2.0F * padding),
        .size = panel.scale * textSize,
        .font = static_cast<TextFont>(theme.rowFont),
    };
    if (text[0] != '\0' && (fit != fit_ || !sameText(text, text_))) {
        fit_ = fit;
        divide(text);
    }
    const float highest = stripHeight(fit.size, mostLines, panel.scale);
    const float height = stripHeight(static_cast<float>(size_), second_ ? 2 : 1, panel.scale);
    const Box strip = text[0] != '\0' ? panel.strip(theme, height, highest) : Box{};
    const char *const texts[mostLines] = {first_, second_};
    for (int32_t i = 0; i < mostLines; i++) {
        if (strip.height > 0.0F && texts[i]) {
            const float down = (static_cast<float>(i) * lineHeight) - ((fieldHeight - lineHeight) * 0.5F);
            const Box line = {
                .x = strip.x + padding,
                .y = strip.y + (panel.scale * paddingTop) + (static_cast<float>(size_) * down),
                .width = fit.room,
            };
            placeLine(i, texts[i], line, colorOf(theme, ColoredPart::RowText));
        } else {
            lines_[i].setVisible(false);
        }
    }
    return strip;
}

} // namespace ol
