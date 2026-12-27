#pragma once

#include "ol/menu.hpp"

/*
 * Any row of the menu, for a feature that uses one that the player picked:
 *
 *     uint32_t kept[2];
 *
 *     pickRow([](const MenuRow &row) { row.write(kept); });
 *     useRow(MenuRow::of(kept));
 *
 * Rows that only show something, plain numbers, submenus, and rows of a page with an `opened` function cannot be
 * picked, unless that page says that it `hasFixedRows`.
 */

namespace ol {

/* Two hashes, of the title of the page and of the label, which fit in the settings. */
struct MenuRow {
    uint32_t page = 0; /* 0 for no row */
    uint32_t row = 0;

    static MenuRow of(List<const uint32_t> numbers) { return {.page = numbers[0], .row = numbers[1]}; }

    void write(List<uint32_t> numbers) const {
        numbers[0] = page;
        numbers[1] = row;
    }

    explicit constexpr operator bool() const { return page != 0; }
};

/* The next row that the player presses Cross on goes to `picked`, and is not used. They can still open other pages.
 * It ends without a row when they press Cross on the page where it began, or close the menu. */
void pickRow(void (*picked)(const MenuRow &row));

/* The label, or nullptr when the menu does not have this row any more. */
const char *labelOf(const MenuRow &row);

/* Does what Cross does with it in the menu, and tells the player the new value of a toggle or a choice. */
void useRow(const MenuRow &row);

} // namespace ol
