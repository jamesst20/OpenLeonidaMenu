#pragma once

#include "ol/menu.hpp"

/* The order in which the rows of a page are shown: those that the player pinned come first, and those that belong to a
 * switch are left out while it is off. The rows themselves stay where they are, as a page may tell them apart by their
 * place. */

namespace ol {

/* By their place on the page, in the order in which they are shown. */
struct PinnedRows {
    static constexpr int32_t most = 12;

    int16_t rows[most] = {};
    int32_t count = 0;

    [[nodiscard]] constexpr bool contains(int32_t row) const {
        for (int32_t i = 0; i < count; i++) {
            if (rows[i] == row) {
                return true;
            }
        }
        return false;
    }
};

/* Counts the places on the screen, which are more than the rows when there are headings for the pinned ones. */
class RowOrder {
  public:
    static constexpr int32_t heading = -1;

    RowOrder(const Page &page, const PinnedRows &pinned);

    [[nodiscard]] int32_t size() const { return page_.items.size() + headings_ - hidden_; }

    /* Whether a row has a place. A heading has none when nothing below it does. */
    [[nodiscard]] bool isShown(int32_t row) const;

    /* Which row of the page is there, or `heading` for one that is not on the page. */
    [[nodiscard]] int32_t rowAt(int32_t place) const;
    [[nodiscard]] int32_t placeOf(int32_t row) const;

    /* The row or the heading. */
    [[nodiscard]] const Item &itemAt(int32_t place) const;
    [[nodiscard]] bool isOnlyText(int32_t place) const { return itemAt(place).isOnlyText(); }

    /* Among the rows that are shown, from 1 and without headings and notes. That of the last place is their number. */
    [[nodiscard]] int32_t positionOf(int32_t place) const;

  private:
    const Page &page_;
    const PinnedRows &pinned_;
    int32_t headings_ = 0;
    int32_t hidden_ = 0;
};

} // namespace ol
