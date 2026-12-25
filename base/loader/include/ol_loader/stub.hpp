#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/* The machine code that the loader puts into the game, between the game's own calls and the core. */

namespace ol::loader {

using MachineCode = std::vector<uint8_t>;

/* Each calls the routine that the game had there, and the core. */
MachineCode frameTrampoline(uint64_t lockAcquire, uint64_t tick);

/* What it takes to run the tick from a call that is not the frame hook's. All of them are addresses. */
struct FrameCalls {
    uint64_t tick;
    uint64_t lock; /* the one that the frame hook's call takes */
    uint64_t lockEnter;
    uint64_t lockLeave;
    uint64_t player; /* of the pointer to the local player */
};

/* The game reads the controller once in each frame. With `frame`, that also runs the tick, with the lock, as long as
 * there is a player. */
MachineCode padTrampoline(uint64_t previous, uint64_t corePad, const FrameCalls *frame = nullptr);

MachineCode renderTrampoline(uint64_t previous, uint64_t coreRender);
MachineCode imageTrampoline(uint64_t previous, uint64_t coreImage);
MachineCode soundTrampoline(uint64_t previous, uint64_t coreSound);

/* Runs a routine of the menu in the middle of the game's code, with all registers as they were. `replaced` is the code
 * that made room for the jump to here. It runs next, and then the game goes on at `next`. When the routine returns 0,
 * the function of the game returns instead. */
MachineCode codeTrampoline(uint64_t routine, std::span<const uint8_t> replaced, uint64_t next);

/*
 * Runs in the game on the frame hook's call. It runs
 * mmap(hint, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0) and stores the
 * address of the new memory at its start, the only place the game's thread knows it can write to.
 * Then it goes on to lockAcquire with the original argument, so the call behaves as before.
 */
MachineCode allocationStub(uint64_t mmap, uint64_t hint, size_t size, uint64_t lockAcquire);

} // namespace ol::loader
