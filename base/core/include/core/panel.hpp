#pragma once

#include "ol/box.hpp"
#include "ol/theme.hpp"

/* Where the menu panel, the one with the categories and its parts go on the stage. */

namespace ol {

struct Panel {
    Box frame;
    Box header;
    Box titleBar;
    Box firstRow;
    Box footer;
    Box hints; /* what the buttons do, outside of the frame unless hintsInside */
    bool hintsInside = false;
    float left; /* edges of the whole menu, with the categories */
    float top;
    float radius;
    float scale;   /* of paddings and lines */
    float content; /* of text and icons, which shrink to fit low rows */
    int32_t rowCount;

    Panel(const Theme &theme, int32_t rowCount);

    /* The panel with the categories, left of the one with the page. */
    static Panel ofCategories(const Theme &theme, const Panel &page, int32_t rowCount);

    [[nodiscard]] Box row(int32_t index) const {
        return firstRow.moved(0.0F, static_cast<float>(index) * firstRow.height);
    }

    /* How many rows fit on the screen, up to the user's limit. */
    static int32_t fittingRows(const Theme &theme);

  private:
    void divide(const Theme &theme, int32_t headerHeight, int32_t footerHeight);
};

/* The card beside the menu: a title, a picture twice as wide as high, and a caption. */
struct Card {
    Box frame;
    Box title;
    Box picture;
    Box caption;

    Card(const Theme &theme, const Panel &panel);
};

/* Pulls the offsets back to where the panel stops at the edge of the screen. */
void fitOffsets(Theme &theme);

} // namespace ol
