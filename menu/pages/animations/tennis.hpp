#pragma once

#include "animations/clip.hpp"

/* Swings a tennis racket, if the player has one, and else an empty hand. */
void swingRacket();
extern const ol::Feature tennisFeature;

inline constexpr const ol::OffsetId *tennisNeeds =
    ol::needs<clipNeeds, menu::addresses::animationFiles, ol::natives::pedVehicle, ol::Inventory::weaponNeeds>;
