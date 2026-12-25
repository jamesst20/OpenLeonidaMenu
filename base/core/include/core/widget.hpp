#pragma once

#include "core/panel.hpp"
#include "ol/gfx.hpp"

namespace ol {

/* Draws the shapes on the rows: switches, sliders, arrows and the lines beside headings. */
class RowPainter {
  public:
    /* Distances from the panel's right edge, in stage units at a scale of 100%. */
    static constexpr float choiceTextEnd = 161.7F;
    static constexpr float sliderTextMiddle = 56.7F;

    struct Colors {
        uint32_t accent;
        uint32_t arrows;
    };

    /* The gradient has the colors of the controls, of which the accent is one. */
    RowPainter(const Panel &panel, const gfx::Shape &shape, const gfx::Gradient &gradient, const Colors &colors)
        : panel_(panel), shape_(shape), gradient_(gradient), colors_(colors) {}

    [[nodiscard]] const Panel &panel() const { return panel_; }

    void drawSubmenuArrow(int32_t row) const;
    void drawChoiceArrows(int32_t row) const;
    void drawSwitch(int32_t row, bool on) const;

    /* A dot after the label. Returns where it ends. */
    [[nodiscard]] float drawChangedDot(int32_t row, float labelEnd) const;

    /* The slider becomes shorter when the label, which ends at labelEnd, needs its place. */
    void drawSlider(int32_t row, float labelEnd, float fill) const;
    void drawHeadingLines(int32_t row, float textWidth) const;

    /* Beside the panel, on pages with more rows than it shows. */
    void drawScrollbar(int32_t scroll, int32_t total) const;

  private:
    [[nodiscard]] float rightEdge(float distance) const { return panel_.frame.right() - (panel_.scale * distance); }

    [[nodiscard]] float middleOf(int32_t row) const {
        const Box box = panel_.row(row);
        return box.y + (box.height * 0.5F);
    }

    void drawArrow(int32_t row, float distance, float width, float height, float thickness) const;
    void drawOutline(const Box &box, float radius) const;
    void drawGradient(const Box &box, float radius, float turn = 0.0F) const;

    const Panel &panel_;
    const gfx::Shape &shape_;
    const gfx::Gradient &gradient_;
    Colors colors_;
};

} // namespace ol
