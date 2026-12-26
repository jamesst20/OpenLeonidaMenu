#pragma once

#include "ol/ol.hpp"

/* What the game remembers about everything that can be found: scans, cards, relics and more. This only reads it. */

struct Find {
    uint16_t entry;  /* in the list of places */
    uint32_t record; /* its number in the game */
};

/* Sorted by entry. */
extern const ol::List<const Find> allFinds;

/* Whether the player has found what is there. False too for a place that the game keeps no record of. */
bool isFound(const ol::CatalogEntry &entry);

/* Whether the game keeps a record of what is there, as far as the menu knows. */
bool hasFind(const ol::CatalogEntry &entry);

struct FindCount {
    int32_t found = 0;
    int32_t all = 0; /* 0 while no save is loaded */
};

FindCount countFinds();

enum class Unlock : uint8_t {
    Done,
    Already, /* it was found before, or the game keeps no record of it */
    Hidden,  /* the game does not let anybody find it yet */
    Failed,  /* it is not what the menu expects, or it is still not found */
};

/* Has the game mark it as found, with everything that belongs to that. It cannot be undone. */
Unlock unlockFind(const ol::CatalogEntry &entry, bool showsMessage);

inline constexpr auto unlockNeeds =
    ol::listOf<menu::addresses::discoverables, menu::addresses::findMark, menu::addresses::findMarkCounted>;
