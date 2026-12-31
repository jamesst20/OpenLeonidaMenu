#pragma once

#include "ol/ol.hpp"

/* What people are doing, as the game keeps it. */

enum class TaskKind : uint32_t {
    MeleeMove = 0x8b,
    ThingToDo = 0xa4, /* or one of their own, such as sitting */
    Flee = 0xcf,
    Phone = 0x162,
};

/* The running task of a kind, or 0. The person is the game's own object. */
uintptr_t findTask(uintptr_t person, TaskKind kind);

bool isDoing(const ol::Person &person, TaskKind kind);

/* They hold their phone, on foot or in a vehicle. */
bool isUsingPhone(const ol::Person &person);

inline constexpr auto taskNeeds = ol::listOf<menu::addresses::personTasks, menu::addresses::taskFind>;
