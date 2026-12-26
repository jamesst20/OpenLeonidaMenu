#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/* The machine code that the loader puts into the game, between the game's own calls and the core. */

namespace ol::loader {

using MachineCode = std::vector<uint8_t>;

/* Each calls the routine that the game had there, and the core. */
MachineCode padTrampoline(uint64_t previous, uint64_t corePad);
MachineCode renderTrampoline(uint64_t previous, uint64_t coreRender);
MachineCode imageTrampoline(uint64_t previous, uint64_t coreImage);
MachineCode soundTrampoline(uint64_t previous, uint64_t coreSound);

/* Runs a routine of the menu in the middle of the game's code, with all registers as they were. `replaced` is the code
 * that made room for the jump to here. It runs next, and then the game goes on at `next`. When the routine returns 0,
 * the function of the game returns instead. */
MachineCode codeTrampoline(uint64_t routine, std::span<const uint8_t> replaced, uint64_t next);

/* What the routine that sets memory aside keeps. All zero at first. */
struct MemoryRequest {
    enum Stage : uint32_t { NotStarted, Asks, Fills, Protects, Done };

    uint32_t inside;  /* calls that have not returned */
    uint32_t isTaken; /* only one call does the work */
    uint32_t stage;
    int32_t protectResult;
    uint64_t region; /* what mmap returned */
};

/* For the controller slot: calls the previous routine, and the first time also asks the system for `size` bytes, fills them
 * with their own address so that they are really there, and makes the first `codeSize` of them read-only, which gives these
 * an entry of their own in the system's list. `systemCall` is a `syscall` instruction of the system's library with a
 * return after it. */
MachineCode memoryStub(uint64_t previous, uint64_t request, uint64_t systemCall, uint64_t size, uint64_t codeSize);

/* What the test routine for the controller slot keeps, and what it needs. All zero at first but for the context. */
struct PadProbe {
    uint32_t inside;    /* calls that have not returned */
    uint32_t calls;
    uint32_t isBusy;    /* one call at a time asks the game */
    uint32_t rounds;    /* how often it asked */
    uint32_t stage;     /* 1 waits for the lock, 2 asks, 3 gives the lock back, 0 none of it */
    uint32_t unused[3];
    uint64_t result[4]; /* of the native */
    uint64_t last[4];   /* the first two are the last whole result */
    uint64_t context[10]; /* a NativeContext, which has 0x48 bytes */
};

/* Calls the previous routine, and then a native without arguments while it has the lock. */
MachineCode padProbe(uint64_t previous, uint64_t probe, uint64_t lock, uint64_t lockEnter, uint64_t native, uint64_t lockLeave);

} // namespace ol::loader
