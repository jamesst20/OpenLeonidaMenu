#include "ol_loader/inject.hpp"

#include <array>
#include <vector>

#include <unistd.h>

#include "ol_loader/log.hpp"
#include "ol_loader/stub.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

namespace {

/* The unused code space for the stub. */
using Cave = std::array<uint8_t, 0x80>;

/* Looks for it between the end of the game's code and the end of the page. Returns 0 when there is none. */
uint64_t findCave(const Game &game) {
    constexpr uint64_t mappedPage = 0x4000; /* the console maps files in larger pages than the processor's */
    const uint64_t codeEnd = game.address(addresses::codeEnd);
    const uint64_t start = (codeEnd + sizeof(Cave)) / sizeof(Cave) * sizeof(Cave);
    const uint64_t end = (codeEnd + mappedPage - 1) / mappedPage * mappedPage;
    std::vector<uint8_t> room(end - start);
    if (!game.process.readBytes(start, room)) {
        return 0;
    }
    const std::optional<size_t> place = findUnusedRoom(room, sizeof(Cave));
    return place ? start + *place : 0;
}

/* Waits for the game's thread to store the address of the new memory at its start. */
std::optional<uint64_t> waitForAddress(const Process &process, uint64_t hint) {
    constexpr int mostTries = 500;
    constexpr useconds_t pause = 10'000;
    for (int i = 0; i < mostTries && !process.isGone(); i++) {
        if (const uint64_t address = process.read<uint64_t>(hint).value_or(0)) {
            return address;
        }
        usleep(pause);
    }
    return std::nullopt;
}

/* Lets the game's thread run the stub once, in place of the call at the frame hook. */
std::optional<uint64_t> runStub(const Process &process, uint64_t hook, const CallCode &original, uint64_t stub,
                                uint64_t hint) {
    if (!process.patch(hook, encodeCall(hook, stub))) {
        log("alloc: could not patch the frame hook site");
        return std::nullopt;
    }
    const std::optional<uint64_t> address = waitForAddress(process, hint);
    if (!process.patch(hook, original)) {
        log("alloc: could not restore the frame hook site ", Hex{hook});
    }
    if (!address) {
        log("alloc: timed out waiting for the game thread to run mmap");
        return std::nullopt;
    }
    if (*address != hint) { /* the stub stores the address there, so anything else is not from it */
        log("alloc: found ", Hex{*address}, " at ", Hex{hint}, ", which is not from our mmap");
        return std::nullopt;
    }
    return address;
}

} // namespace

std::optional<uint64_t> allocateInGame(const Game &game, uint64_t hint, size_t size) {
    const Process &process = game.process;
    const uint64_t hook = game.address(addresses::frameHook);
    const uint64_t lockAcquire = game.address(addresses::lockAcquire);
    const uint64_t cave = findCave(game);
    if (cave == 0) {
        log("alloc: no unused room after the game's code at ", Hex{game.address(addresses::codeEnd)});
        return std::nullopt;
    }
    if (!isReachable(hook, cave)) {
        log("alloc: cave ", Hex{cave}, " is out of reach of ", Hex{hook});
        return std::nullopt;
    }

    uint64_t mmap = process.systemFunction("mmap");
    if (mmap == 0) {
        mmap = process.systemFunction("sceKernelMmap");
    }
    if (mmap == 0) {
        log("alloc: could not find mmap in pid ", process.id());
        return std::nullopt;
    }

    const auto original = process.read<CallCode>(hook);
    if (!original || !isCall(*original, hook, lockAcquire)) {
        log("alloc: frame hook site ", Hex{hook}, " is not the expected lock call");
        return std::nullopt;
    }
    const MachineCode stub = allocationStub(mmap, hint, size, lockAcquire);
    if (stub.size() > sizeof(Cave)) {
        log("alloc: stub does not fit in the code cave");
        return std::nullopt;
    }

    std::optional<uint64_t> address;
    if (process.patch(cave, stub)) {
        address = runStub(process, hook, *original, cave, hint);
    } else {
        log("alloc: could not write the stub");
    }
    /* Any thread that is still in the stub gets time to leave it. */
    usleep(20'000);
    if (!process.patch(cave, Cave{})) {
        log("alloc: could not clear the code cave at ", Hex{cave});
    }
    if (address) {
        log("alloc: mapped ", Hex{size}, " bytes at ", Hex{*address});
    }
    return address;
}

} // namespace ol::loader
