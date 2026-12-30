#pragma once

#include "teleport/locations.hpp"

/*
 * What the player already has of the things in locations.hpp. The game is asked about a few of them in each frame, but
 * only while a row shows it. For lists that the game does not tell enough about, nothing is known.
 */

namespace found {

enum class State : uint8_t { Unknown, Missing, Found };

inline constexpr auto stateNeeds = ol::listOf<menu::natives::collectibleFound, menu::natives::saveBits>;

/* What was seen last. */
State stateOf(const ol::CatalogEntry &entry);

/* Asks the game now. */
State readState(const ol::CatalogEntry &entry);

/* Whether the game tells if the player has it. */
bool isKnown(const ol::CatalogEntry &entry);

/* Whether the game tells which things of a group the player has, and whether it at least tells how many. */
bool isKnownFor(const ol::CatalogGroup &group);
bool isCountedFor(const ol::CatalogGroup &group);

struct Progress {
    int32_t count = 0;
    int32_t total = 0; /* 0 until all of them were looked at */
};

Progress progressOf(ol::List<const ol::CatalogGroup> groups);

/* The nearest one that was not found when it was seen last, whatever its height, or nullptr. */
const ol::CatalogEntry *nearestMissing(ol::List<const ol::CatalogGroup> groups, const ol::Vec3 &place);

/* What the game counts for the whole of it, in percent, or less than 0 while that is not known. */
float wholeGame();

extern const ol::Feature feature;

} // namespace found
