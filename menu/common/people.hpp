#pragma once

#include "ol/ol.hpp"

/* The people and animals of the game, in groups. */
extern const ol::List<const ol::CatalogGroup> peopleGroups;

/* What the game's guide calls an animal, in the player's language. nullptr for people. For the pages with these lists.
 */
const char *guideNameOf(const ol::CatalogEntry &entry);

/* What a person or an animal is called on these pages, or nullptr when it is on none of them. */
const char *personName(uint64_t model);

bool isAnimalModel(uint64_t model);

enum class Sex : uint8_t { Unknown, Female, Male };

/* Unknown for animals, and for the story characters other than Lucia and Jason. */
Sex sexOf(uint64_t model);

/* The game knows it for everybody. */
Sex sexOf(const ol::Person &person);

/* Whether the menu may change what they wear: not for the few models that are young or may be, not for who wears
 * nothing by nature, and not for who is on no page of people. */
bool mayChangeClothesOf(uint64_t model);

/* The model of somebody in it. */
uint64_t randomModel(const ol::CatalogGroup &group);

/* Walks off in any direction, and keeps walking. */
void walkAround(const ol::Person &person);

namespace peopleGroup {

inline constexpr int32_t police = 2;
inline constexpr int32_t gangs = 4;
inline constexpr int32_t men = 8;

/* The animals are the last groups. */
inline constexpr int32_t firstAnimals = 19;
inline constexpr int32_t animals = 7;

} // namespace peopleGroup
