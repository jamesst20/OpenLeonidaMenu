#pragma once

#include "misc/mission_control.hpp"
#include "self/character_remake.hpp"

/* Missions look for the body of Jason or Lucia, not for the player. So when the player is somebody with a whole body
 * of their own, the game makes Jason or Lucia anew as that person. Then missions start, and their scenes show them. */
extern bool playsMissions;
extern const ol::Feature storyRoleFeature;

/* While the game makes a body. The player is somebody else for these seconds. */
bool isRoleChanging();

/* Whether the own body of the player was made from another model. */
bool hasRole();

/* The model of Jason or Lucia for their body, also when it was made from another one. Or else the model it has. */
uint64_t storyModelOf(const ol::Person &person);

/* Why the player cannot have their usual body now, or nullptr. */
const char *reasonToKeepRole();

/* Has the game make the usual body again. Returns false when it does not begin, and tells why. */
bool endRole();

inline constexpr const ol::OffsetId *storyRoleNeeds =
    ol::needs<CharacterRemake::needs, menu::natives::playerBecome, menu::natives::playerHasControl>;
