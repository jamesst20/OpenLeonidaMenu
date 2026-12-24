#pragma once

#include "ol/ol.hpp"

/* Food and other items that lie on the ground, until the player walks to them. */
namespace laidItems {

/* Puts so many of an item in front of the player, as one object. */
void put(ol::ItemId item, int32_t amount);

/* Gives the player what they stand at. Call it every frame. */
void update();

void reset();

} // namespace laidItems

inline constexpr auto laidItemNeeds =
    ol::listOf<ol::propNeeds, ol::natives::entityKeep, ol::Entity::removeNeeds, ol::Entity::moveNeeds,
               ol::Inventory::itemNeeds, ol::addresses::itemCatalog>;
