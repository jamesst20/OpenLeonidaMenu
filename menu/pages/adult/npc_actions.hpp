#pragma once

#include "animations/clip.hpp"
#include "who/who.hpp"

#include "ol/ol.hpp"

/* In-game prompts on downed NPCs: Take their clothes, Set on fire and Undress. */
extern bool npcActionsEnabled;
void onNpcActionsToggle();
extern const ol::Feature npcActionsFeature;

inline constexpr auto npcActionsNeeds =
    ol::listOf<menu::addresses::stickPrompts, ol::addresses::lockEnter, ol::addresses::lockLeave,
               ol::addresses::entityLists, ol::addresses::entityObject, ol::addresses::entityHandle,
               ol::natives::entityBone, menu::natives::interactionGroupAdd, menu::natives::interactionGroupRemove,
               menu::natives::interactionOptionAdd, menu::natives::interactionOptionText,
               menu::natives::interactionOptionEnable, menu::natives::interactionOptionExists,
               menu::natives::interactionOptionDone, menu::natives::entityBurn, menu::natives::pedIsDown,
               ol::Clothes::needs, clipNeeds, ol::natives::pedStopTasks>;

inline constexpr ol::Item npcActionsItem =
    who::forPlayer(ol::Toggle("Downed NPC prompts", npcActionsEnabled)
                       .onChange(onNpcActionsToggle)
                       .needs(ol::needs<npcActionsNeeds>)
                       .about("Adds Undress, Take their clothes and Set on fire to prompts on downed people"));
