#pragma once

#include "ol/menu.hpp"

namespace ol {

/* Finds the rows whose label has all words of the text, on a page and on the pages below it. Returns a page with those
 * rows, which work there as they do on their own page. A search from that page starts where the last one did. */
const Page &search(const Page &page, const char *text);

/* A row and the page that it is on. */
struct PageRow {
    const Page *page;
    const Item *item;
};

/* Where a row was found, when the page is the one with the results. Any other row is on its own page. */
PageRow originOf(const Page &page, const Item &item);

/* The same for a row that is about to be used. The pages of a catalog share their rows, so this page gets its own ones
 * back first. */
PageRow openOriginOf(const Page &page, const Item &item);

/* The last text that was searched for. */
const char *lastSearch();

} // namespace ol
