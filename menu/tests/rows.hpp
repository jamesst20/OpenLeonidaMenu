#pragma once

#include "game.hpp"

/* Rows by their name, wherever they stand in the menu, so that a test does not break when a row gets another place. For
 * a name that is there more than once, choose the page first: the rows on it and on the pages below it come first. */
namespace rows {

/* Goes to the row, over other pages when it is not on this one. Returns false when there is none. */
bool select(const char *label);

/* The same, and presses Cross on it. */
bool choose(const char *label);

} // namespace rows
