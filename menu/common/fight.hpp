#pragma once

#include "common/tasks.hpp"
#include "ol/ol.hpp"

/* Making other people fight. */

/* Who somebody belongs to decides whom they like. */
enum class PersonGroup : uint32_t {
    None = 0,
    Player = 0x6f0783f5,
    Police = 0xa49e591c,
    HatesPlayer = 0x4bad542c,
    Zombies = 0x00f2bfe2,
};

PersonGroup groupOf(const ol::Person &person);
void setGroup(const ol::Person &person, PersonGroup group);

/* Whether they were made to attack the player. */
bool isEnemy(const ol::Person &person);

/* Whether they are on the side of the player. */
bool isFriend(const ol::Person &person);

/* Lets them fight anybody instead of running away. */
void makeBrave(const ol::Person &person);

/* Ends a fight, and what else they were made to do. */
void calmDown(const ol::Entity &entity);

bool fightsPlayer(const ol::Person &person);

/* Whether they were made to attack the player, or do it for a reason of their own. */
bool isAgainstPlayer(const ol::Person &person);

/* Kills a person or blows up a vehicle. */
void killEntity(const ol::Entity &entity);

inline constexpr auto fightNeeds =
    ol::listOf<menu::natives::pedGroup, ol::natives::pedSetGroup, menu::natives::pedCombatFlag,
               menu::natives::pedCombatAbility, menu::natives::pedCombatMovement, menu::natives::pedIgnoreEvents,
               ol::natives::pedAttack, ol::natives::pedStopTasks>;
inline constexpr auto calmNeeds =
    ol::listOf<menu::natives::pedGroup, ol::natives::pedSetGroup, menu::natives::pedIgnoreEvents,
               ol::natives::pedStopTasks, menu::natives::pedInCombat, taskNeeds>;
inline constexpr auto friendNeeds = ol::listOf<menu::natives::pedGroup, menu::addresses::personGroups>;
