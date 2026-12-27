#pragma once

#include "core/search.hpp"

/* The core's side of pickRow. */

namespace ol {

/* Whether the next row is picked rather than used. */
bool isPickingRow();

/* Call it after every frame of the menu with the page that is shown, so that it knows where picking began. */
void notePickingPage(const Page &shown);

/* The player pressed Cross on this one, on the page that is shown. */
void offerRow(const PageRow &row, const Page &shown);

void stopPicking();

} // namespace ol
