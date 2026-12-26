#pragma once

#include "ol/ol.hpp"

/* How the game puts an item in the world. */
struct ItemPickup {
    uint32_t item = 0;
    uint32_t pickup = 0; /* the kind of pickup */
    uint64_t model = 0;
};

/* Sorted by item. */
extern const ol::List<const ItemPickup> itemPickups;

/* Puts it on the ground in front of the player, some frames later. */
void dropItem(uint32_t item);

/* The game takes two more numbers for a pickup, and one of them may be the item. */
extern int32_t pickupWay;
extern const char *const pickupWayNames[];

inline constexpr auto pickupNeeds = ol::listOf<ol::modelNeeds, menu::natives::pickupCreate>;
