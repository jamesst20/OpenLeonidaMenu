#pragma once

#include "common/arranged.hpp"
#include "common/fixed_list.hpp"

#include "ol/ol.hpp"

/* What the player and others wear, piece by piece. Whom it is about comes from who.hpp. */
extern const Rows randomOutfitRows;
extern const Rows othersOutfitRows; /* only for others */
extern const Rows hairRows;
extern const Rows tattooRows;
extern const Rows outfitOptionRows;
extern const Rows clothesRows;
extern const Rows faceRows;
extern const Rows savedOutfitRows;
extern const ol::Feature wardrobeFeature;

/* Tells the lock that the next clothes are meant to be there. */
void allowNewOutfit();

/* The number of the tie that the menu lent to the player, or nullptr. Nothing is lent any more once it is 0. */
int32_t *lentTie();

/* What the player wears now, for wearing it again after having been somebody else. */
void rememberClothes();
void wearRememberedClothes();

/* What somebody wears that the wardrobe can change, with hair, beard and tattoos, but without lent ties. */
using WornClothes = FixedList<ol::ClothesPiece, 96>;
WornClothes wardrobePiecesOf(const ol::Person &person);

/* Lets the wardrobe take off tops and bottoms without putting something else in their place. */
extern bool allowPartialNudity;
