#pragma once

#include <cstdint>
#include <vector>

#include <sys/types.h>

#include "ol_loader/game.hpp"

/* What the system knows about the memory of a process. Only looks. */

namespace ol::loader {

struct Mapping {
    uint64_t start;
    uint64_t end;
    int32_t protection;
};

/* The memory of a process as the system lists it, or nothing. */
std::vector<Mapping> mappingsOf(pid_t id);

constexpr uint64_t pageSize = 0x4000; /* of the console's memory mappings */

/* The `syscall` instruction in the system's getpid, if that looks as it always did; or 0. */
uint64_t findSystemCall(const Game &game);

/* Whether the function returns right after that instruction, also when the call fails, so that others can call it there. */
bool doesReturnAfter(const Game &game, uint64_t systemCall);

/* Whether the system lists exactly these pages, with this protection. A change of protection is for a whole entry of that
 * list, so it must not hold anything else. */
bool isOwnEntry(pid_t id, uint64_t start, uint64_t size, int32_t protection);

} // namespace ol::loader
