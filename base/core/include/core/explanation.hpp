#pragma once

#include "core/panel.hpp"
#include "ol/gfx.hpp"
#include "ol/overlay.hpp"

/* What the selected row does, in one or two lines under the menu. */

namespace ol {

inline constexpr size_t explanationCapacity = 200;

class ExplanationText {
  public:
    bool create(const gfx::Object &menu, const gfx::TextShadow &shadow);

    /* Returns the place of the strip to draw behind it. Its height is 0 when there is no text, or no room for it. */
    Box show(const char *text, const Panel &panel, const Theme &theme);

  private:
    static constexpr int32_t mostLines = 2;

    /* What the lines were divided for. */
    struct Fit {
        float room = 0.0F;
        float size = 0.0F; /* that the text would like to have */
        TextFont font = TextFont::Condensed;

        bool operator==(const Fit &) const = default;
    };

    void divide(const char *text);
    bool divideAt(float size);
    [[nodiscard]] bool fits(const char *text) const;
    void placeLine(int32_t index, const char *text, Box box, uint32_t color) const;

    gfx::Text lines_[mostLines];
    char text_[explanationCapacity] = {};  /* all of it */
    char first_[explanationCapacity] = {}; /* its first line */
    const char *second_ = nullptr;         /* its second line, in text_, or nullptr */
    Fit fit_;
    int32_t size_ = 0; /* of the font */
};

} // namespace ol
