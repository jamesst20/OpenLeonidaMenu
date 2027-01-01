#pragma once

#include "core/panel.hpp"
#include "ol/gfx.hpp"

namespace ol {

struct ViewRow;

/* The gradient belongs to nothing yet, and is only used for a fill that has one. */
void drawFill(const gfx::Shape &shape, const gfx::Gradient &gradient, const Box &box, float radius, const Fill &fill);

/* Draws the shapes on the rows: switches, sliders, arrows and the lines beside headings. */
class RowPainter {
  public:
    /* Distances from the end of the row, in stage units at a scale of 100%. */
    static constexpr float choiceTextEnd = 161.7F;
    static constexpr float sliderTextMiddle = 56.7F;
    static constexpr float sampleWidth = 27.0F;
    static constexpr float sliderEnd = 128.5F;
    static constexpr float gapBeside = 14.0F; /* between a sample or a dot and what is left of it */

    RowPainter(const Panel &panel, const gfx::Shape &shape, const gfx::Gradient &gradient, const Look &look)
        : panel_(panel), shape_(shape), gradient_(gradient), look_(look), colors_(&look.row) {}

    [[nodiscard]] const Panel &panel() const { return panel_; }
    [[nodiscard]] const Look &look() const { return look_; }
    [[nodiscard]] const RowLook &colors() const { return *colors_; }

    [[nodiscard]] bool isSelected() const { return colors_ == &look_.selectedRow; }

    /* For what is drawn from now on. */
    void useSelected(bool isSelected) { colors_ = isSelected ? &look_.selectedRow : &look_.row; }

    /* What is drawn from now on is pushed to the side. */
    void push(float distance) { shift_ = panel_.scale * distance; }

    /* The box of a row, which its answer may push to the side. A bar that does not reach the edges has it inside. */
    [[nodiscard]] Box rowBox(int32_t row) const;

    /* Where a row without a control has a mark or a button. */
    [[nodiscard]] Box endOf(int32_t row, float size) const;

    /* At the right end of a row without a control, or else after its label. */
    void drawMark(int32_t row, float labelEnd, const ViewRow &look) const;

    void drawSubmenuArrow(int32_t row) const;
    void drawChoiceArrows(int32_t row) const;
    /* `place` is how far the knob is to the right, 0 to 1. */
    void drawSwitch(int32_t row, bool on, float place) const;

    /* A dot after the label. Returns where it ends. */
    [[nodiscard]] float drawChangedDot(int32_t row, float labelEnd) const;

    /* The dot for something new. `distance` is where it ends. Returns how much room it takes, with the gap beside it.
     */
    [[nodiscard]] float drawDot(int32_t row, float distance) const;

    /* A sample of a color. `distance` is where it ends. */
    void drawSample(int32_t row, float distance, uint32_t color) const;

    /* The slider becomes shorter when the label, which ends at labelEnd, needs its place. `distance` is where the
     * slider ends. */
    void drawSlider(int32_t row, float labelEnd, float distance, float fill) const;
    void drawHeadingLines(int32_t row, float textWidth) const;

    /* Beside the panel, on pages with more rows than it shows. */
    void drawScrollbar(float scroll, int32_t total) const;

  private:
    [[nodiscard]] float rightEdge(int32_t row, float distance) const {
        return rowBox(row).right() - (panel_.scale * distance);
    }

    [[nodiscard]] float middleOf(int32_t row) const {
        const Box box = panel_.row(row);
        return box.y + (box.height * 0.5F);
    }

    /* A radius of the theme, for a part that is only so high. */
    [[nodiscard]] float radiusFor(int32_t radius, float height) const {
        return clamp(panel_.scale * static_cast<float>(radius), 0.0F, height * 0.5F);
    }

    void drawArrow(int32_t row, float distance, float width, float height, float thickness) const;

    /* In the middle of the row's height, from `left` on. */
    void drawCircle(int32_t row, float left, float size, uint32_t color) const;

    const Panel &panel_;
    const gfx::Shape &shape_;
    const gfx::Gradient &gradient_;
    const Look &look_;
    const RowLook *colors_;
    float shift_ = 0.0F;
};

} // namespace ol
