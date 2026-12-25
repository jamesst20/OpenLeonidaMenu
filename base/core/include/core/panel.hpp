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
    float left; /* edge of the whole menu, with the categories */
    float radius;
    float scale;   /* of paddings and lines */
    float content; /* of text and icons, which shrink to fit low rows */
    int32_t rowCount;

    Panel(const Theme &theme, int32_t rowCount);

    /* The panel with the categories, left of the one with the page and level with its top. */
    static Panel ofCategories(const Theme &theme, const Panel &page, int32_t rowCount);

    [[nodiscard]] Box row(int32_t index) const {
        return firstRow.moved(0.0F, static_cast<float>(index) * firstRow.height);
    }

    /* A strip as wide as the panel: under it and the hints, or above it when there is no room for the highest one.
     * Without room there either, its height is 0. */
    [[nodiscard]] Box strip(const Theme &theme, float height, float highest) const;

    /* How many rows fit on the screen, up to the user's limit. */
    static int32_t fittingRows(const Theme &theme);

    /* How many rows a page may show without being higher than the panel with the categories. */
    static int32_t rowsBeside(const Theme &theme, int32_t categoryRows);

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
