#pragma once

#include "ol/menu.hpp"

/* Finds a row again after the menu was built anew, by the title of its page and its label. */

namespace ol {

/* Hashes, as the texts would take a lot of room in the settings. */
struct RowKey {
    uint32_t page = 0; /* 0 for no row */
    uint32_t row = 0;

    explicit constexpr operator bool() const { return page != 0; }
    friend constexpr bool operator==(const RowKey &a, const RowKey &b) = default;
};

/* The item has to be one of the page's own, not a copy. */
RowKey keyOf(const Page &page, const Item &item);

/* Whether the page has the same rows each time. */
constexpr bool hasSameRows(const Page &page) {
    return !page.opened || page.hasFixedRows;
}

struct FoundRow {
    static constexpr int32_t mostSteps = 8;

    const Page *page = nullptr;
    const Item *item = nullptr;
    int16_t steps[mostSteps] = {}; /* the rows to choose, from the first page to this one */
    int32_t stepCount = 0;

    explicit operator bool() const { return item != nullptr; }
};

/* Looks on a page and those below it. It leaves out pages whose rows change, and those that cannot be opened in this
 * version of the game. */
FoundRow findRow(const Page &first, const RowKey &key);

} // namespace ol
