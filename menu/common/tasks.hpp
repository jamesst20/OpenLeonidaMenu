#pragma once

#include "ol/ol.hpp"

/* What people are doing, as the game keeps it. */

enum class TaskKind : uint32_t {
    MeleeMove = 0x8b,
    ThingToDo = 0xa4, /* or one of their own, such as sitting */
    Flee = 0xcf,
};

/* The running task of a kind, or 0. The person is the game's own object. */
uintptr_t findTask(uintptr_t person, TaskKind kind);

bool isDoing(const ol::Person &person, TaskKind kind);

inline constexpr auto taskNeeds = ol::listOf<menu::addresses::personTasks, menu::addresses::taskFind>;
