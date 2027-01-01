#pragma once

#include "ol/outfit.hpp"
#include "ol/person.hpp"

namespace ol {

/* An outfit made from another one still needs that one: the game forgets the pieces that only came with it, and leaves
 * them out of the next change. So the first one stays loaded for as long as somebody wears what was made from it. */
void keepOutfitOf(const Person &person, const Outfit &edited);
void releaseOutfitOf(const Person &person);

/* The first one, or an empty one when they wear something else now. */
Outfit keptOutfitOf(const Person &person);

void updateOutfits();
void resetOutfits();

} // namespace ol
