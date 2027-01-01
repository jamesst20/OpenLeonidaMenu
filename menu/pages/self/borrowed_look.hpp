#pragma once

#include "common/arranged.hpp"

#include "ol/ol.hpp"

/* Looks like somebody else, but stays Jason or Lucia for the game: what they wear are still their own pieces, which
 * only look different. For a whole other person see model.hpp. */
extern const Rows borrowedLookRows;
extern const ol::Feature borrowedLookFeature;

/* How tall the one is whose look the player has, 1 for the usual height, or 0 for the player's own. */
float borrowedHeight();

/* The model that the player should walk like, or 0. */
uint64_t borrowedWalk();
inline constexpr auto borrowedWalkNeeds =
    ol::listOf<ol::modelInfoNeeds, menu::addresses::pedPersonality, menu::addresses::personalityOfModel>;
