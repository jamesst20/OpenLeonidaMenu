#pragma once

#include "ol/ol.hpp"

/* Wardrobe Menu: what the player wears, piece by piece. */
extern const ol::Page wardrobePage;
extern const ol::Feature wardrobeFeature;

/* Tells the lock that the next clothes are meant to be there. */
void allowNewOutfit();

/* The number of the tie that the menu lent to the player, or nullptr. Nothing is lent any more once it is 0. */
int32_t *lentTie();

/* What the player wears now, for wearing it again after having been somebody else. */
void rememberClothes();
void wearRememberedClothes();
