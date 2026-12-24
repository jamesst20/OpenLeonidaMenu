#pragma once

#include "ol/menu.hpp"

namespace ol {

/* Finds the rows whose label has all words of the text, on a page and on the pages below it. Returns a page with those
 * rows, which work there as they do on their own page. A search from that page starts where the last one did. */
const Page &search(const Page &page, const char *text);

/* The last text that was searched for. */
const char *lastSearch();

} // namespace ol
