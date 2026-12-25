#pragma once

/*
 * A message to the player while the menu is open. For a few seconds it stands where the selected row is explained. The
 * help texts of the game wait for each other, so they would come too late for something done often.
 */

namespace ol {

void showNotice(const char *text);

/* nullptr when there is none any more. */
const char *currentNotice();
void endNotice();

} // namespace ol
