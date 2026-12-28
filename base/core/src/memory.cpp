#include "ol/memory.hpp"

#include "core/atomic.hpp"
#include "core/host.hpp"
#include "core/memory_check.hpp"
#include "ol/game.hpp"
#include "ol/log.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr uintptr_t lowest = 0x10000;
constexpr uintptr_t highest = 0x800000000000;

/* What the system says about a page. */
constexpr uint64_t canRead = 1;
constexpr uint64_t canWrite = 2;
constexpr uint64_t allRights = canRead | canWrite;

/* The pages of this frame. One word holds all about a page, as the game's render and audio threads ask too:
 * its number, its rights above that, and then the frame. */
constexpr uint32_t pageBits = 14;
constexpr uint32_t rightsAt = 34;
constexpr uint32_t frameAt = 36;
constexpr uint32_t knownPages = 1024;
constexpr uint64_t mostFrames = 1ULL << (64U - frameAt);
static_assert((highest >> pageBits) <= (1ULL << rightsAt), "the number of a page must fit");

Atomic<uint64_t> pages[knownPages];
Atomic<uint32_t> frame{1};
Atomic<bool> isChecking;

/* The areas that were told already, as their number plus one. 0 is a free place. */
constexpr uint32_t areaBits = 28;
constexpr int32_t mostTold = 24;
Atomic<uint64_t> toldAreas[mostTold];

/* The game's code can be run but not read, so touching it crashes. */
bool overlapsCode(uintptr_t address, size_t size) {
    return address < addresses::codeEnd.get() && address + size > host()->imageBase;
}

bool isInRange(uintptr_t address, size_t size) {
    return address >= lowest && address < highest && size <= highest - address && !overlapsCode(address, size);
}

uint64_t askForRights(uintptr_t address) {
    uintptr_t start = 0;
    uintptr_t end = 0;
    uint32_t protection[2] = {}; /* the system writes only the first */
    const bool isThere = host()->queryMemory(address, &start, &end, protection) == 0;
    return isThere && start <= address && address < end ? protection[0] & allRights : 0;
}

uint64_t rightsOf(uint64_t page) {
    Atomic<uint64_t> &known = pages[page % knownPages];
    const uint64_t key = page | (static_cast<uint64_t>(frame.load()) << frameAt);
    const uint64_t word = known.load();
    if ((word & ~(allRights << rightsAt)) == key) {
        return (word >> rightsAt) & allRights;
    }
    const uint64_t rights = askForRights(page << pageBits);
    known.store(key | (rights << rightsAt));
    return rights;
}

/* The game's own pool, with the inventories and more. The system says that it is not there (seen on firmware 14.42).
 * It counts as one area, so that one line tells whether that is so on other firmwares too. */
constexpr uintptr_t poolStart = 0x80000000000;
constexpr uintptr_t poolEnd = 0x90000000000;

bool isInPool(uintptr_t address) {
    return address >= poolStart && address < poolEnd;
}

/* Once per area, so that one the system is wrong about does not fill the log. */
void tellMissing(uintptr_t address, uint64_t rights, bool writes) {
    const uint64_t area = ((isInPool(address) ? poolStart : address) >> areaBits) + 1;
    for (Atomic<uint64_t> &told : toldAreas) {
        if (told.load() == 0 && told.replace(0, area)) {
            char line[96];
            TextWriter(line).append("memory: would refuse to ", writes ? "write " : "read ", Hex{address}, ", rights ",
                                    rights);
            log(line);
            return;
        }
        if (told.load() == area) {
            return;
        }
    }
}

/* Only tells when the system says that `wanted` rights are missing on a page of it. Nothing is refused for that yet:
 * the system may be wrong about more areas than the pool, and logs from more firmwares have to show which. */
void checkRights(uintptr_t address, size_t size, uint64_t wanted) {
    if (!isChecking.load()) {
        return;
    }
    const uint64_t last = (address + (size > 0 ? size - 1 : 0)) >> pageBits;
    for (uint64_t page = address >> pageBits; page <= last; page++) {
        const uint64_t rights = rightsOf(page);
        if ((rights & wanted) != wanted) {
            const uintptr_t pageStart = page << pageBits;
            tellMissing(pageStart > address ? pageStart : address, rights, wanted != canRead);
            return;
        }
    }
}

bool isAllowed(uintptr_t address, size_t size, uint64_t wanted) {
    if (!isInRange(address, size)) {
        return false;
    }
    checkRights(address, size, wanted);
    return true;
}

/* Of one question, in microseconds. */
uint64_t timeOfQuestion(uintptr_t address) {
    constexpr uint64_t questions = 64;
    const uint64_t start = clockMicroseconds();
    for (uint64_t i = 0; i < questions; i++) {
        askForRights(address);
    }
    return (clockMicroseconds() - start) / questions;
}

} // namespace

void startMemoryCheck() {
    constexpr uint64_t slowest = 20; /* microseconds. A feature may look at some hundred pages in one frame */
    const auto own = reinterpret_cast<uintptr_t>(&pages);
    if (host()->queryMemory == nullptr) {
        log("memory: no check, the system's function was not found");
        return;
    }
    const uint64_t rightsOfOwn = askForRights(own);
    const uint64_t rightsOfGame = askForRights(addresses::playerPed.get());
    const uint64_t rightsOfNothing = askForRights(lowest);
    const uint64_t time = timeOfQuestion(own);
    const bool isRight = rightsOfOwn == allRights && rightsOfGame == allRights && rightsOfNothing == 0;
    char line[160];
    TextWriter(line)
        .append("memory: check ", isRight && time <= slowest ? "only logs" : "OFF", ", rights ")
        .append(rightsOfOwn, " ", rightsOfGame, " ", rightsOfNothing, " (3 3 0 expected), ", time, " us each");
    log(line);
    isChecking.store(isRight && time <= slowest);
}

void forgetPages() {
    const uint32_t next = frame.load() + 1;
    frame.store(next < mostFrames ? next : 1);
}

void resetMemoryCheck() {
    isChecking.store(false);
    for (Atomic<uint64_t> &told : toldAreas) {
        told.store(0);
    }
    forgetPages();
}

namespace memory {

bool isReadable(uintptr_t address, size_t size) {
    return isAllowed(address, size, canRead);
}

bool readBytes(uintptr_t address, void *out, size_t size) {
    if (!isReadable(address, size)) {
        __builtin_memset(out, 0, size);
        return false;
    }
    __builtin_memcpy(out, reinterpret_cast<const void *>(address), size);
    return true;
}

bool writeBytes(uintptr_t address, const void *data, size_t size) {
    if (!isAllowed(address, size, allRights)) {
        return false;
    }
    __builtin_memcpy(reinterpret_cast<void *>(address), data, size);
    return true;
}

uintptr_t readPointer(uintptr_t address) {
    const auto value = read<uintptr_t>(address);
    return isReadable(value, 1) ? value : 0;
}

} // namespace memory

} // namespace ol
