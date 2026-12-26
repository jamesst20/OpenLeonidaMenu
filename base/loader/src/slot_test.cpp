/* Only in the slot test build. The slots hold the addresses of routines and are in data that the game may only read. This
 * writes there as an attached debugger, which gets a copy of the page for the game if need be. The protection stays as it
 * is, also when the write is refused. The game stands still all the time, so it never sees the test bytes. */
#ifdef OL_SLOT_TEST

#include "ol_loader/slot_test.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>

#include <sys/ptrace.h>

#include "ol_loader/attached.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

constexpr size_t pageSize = 0x4000;
constexpr size_t testSize = 8;
constexpr int32_t readOnly = 1;
constexpr int32_t mostTries = 5;
using TestBytes = std::array<uint8_t, testSize>;
constexpr TestBytes pattern = {'L', 'e', 'o', 'n', 'i', 'd', 'a', '3'};

std::optional<Mapping> mappingAt(pid_t id, uint64_t address) {
    for (const Mapping &mapping : mappingsOf(id)) {
        if (address >= mapping.start && address < mapping.end) {
            return mapping;
        }
    }
    return std::nullopt;
}

struct Page {
    uint64_t address = 0;
    std::vector<uint8_t> before;
};

/* Where on the page the test bytes go: the middle of the longest run of words that are zero. */
std::optional<size_t> findEmpty(const Page &page) {
    size_t best = 0;
    size_t bestStart = 0;
    size_t run = 0;
    for (size_t at = 0; at + testSize <= page.before.size(); at += testSize) {
        const auto word = page.before.begin() + static_cast<ptrdiff_t>(at);
        run = std::all_of(word, word + testSize, [](uint8_t byte) { return byte == 0; }) ? run + testSize : 0;
        if (run > best) {
            best = run;
            bestStart = at + testSize - run;
        }
    }
    if (best == 0) {
        return std::nullopt;
    }
    return bestStart + ((best / testSize - 1) / 2 * testSize);
}

struct EmptyPlace {
    Page page;
    size_t offset;
};

/* On the page of the slot, or else on the first other page of the same mapping that has one. */
std::optional<EmptyPlace> findEmptyPlace(const Game &game, const Mapping &mapping, const Page &slotPage) {
    if (const auto offset = findEmpty(slotPage)) {
        return EmptyPlace{.page = slotPage, .offset = *offset};
    }
    for (uint64_t at = mapping.start; at + pageSize <= mapping.end; at += pageSize) {
        Page page = {.address = at, .before = std::vector<uint8_t>(pageSize)};
        if (!game.process.readBytes(at, page.before)) {
            continue;
        }
        if (const auto offset = findEmpty(page)) {
            return EmptyPlace{.page = std::move(page), .offset = *offset};
        }
    }
    return std::nullopt;
}

struct Findings {
    bool isAsSeen = false;    /* the page is the same as before attaching */
    bool isAccepted = false;  /* the slot's own value */
    bool isArrived = false;   /* the test bytes */
    bool isRestored = true;
    int error = 0;
};

bool holds(Attached &debugger, uint64_t address, const std::vector<uint8_t> &bytes) {
    std::vector<uint8_t> now(bytes.size());
    return debugger.copy(PIOD_READ_D, address, now.data(), now.size()) && now == bytes;
}

Findings writeWhileStopped(Attached &debugger, const Page &page, size_t slot, const std::optional<EmptyPlace> &empty) {
    Findings findings;
    const auto isAsBefore = [&] {
        return holds(debugger, page.address, page.before) && (!empty || holds(debugger, empty->page.address, empty->page.before));
    };
    findings.isAsSeen = isAsBefore();
    findings.error = debugger.error();
    if (!findings.isAsSeen) {
        return findings;
    }
    uint64_t routine = 0;
    std::copy_n(page.before.begin() + static_cast<ptrdiff_t>(slot), sizeof routine, reinterpret_cast<uint8_t *>(&routine));
    findings.isAccepted = debugger.copy(PIOD_WRITE_D, page.address + slot, &routine, sizeof routine);
    findings.error = debugger.error();
    if (findings.isAccepted && empty) {
        TestBytes bytes = pattern;
        const bool isWritten = debugger.copy(PIOD_WRITE_D, empty->page.address + empty->offset, bytes.data(), bytes.size());
        findings.error = debugger.error();
        std::vector<uint8_t> wanted = empty->page.before;
        std::ranges::copy(pattern, wanted.begin() + static_cast<ptrdiff_t>(empty->offset));
        findings.isArrived = isWritten && holds(debugger, empty->page.address, wanted);
    }
    for (int32_t i = 0; i < mostTries; i++) {
        findings.isRestored = isAsBefore();
        if (findings.isRestored) {
            break;
        }
        TestBytes zeros = {};
        if (empty) {
            static_cast<void>(debugger.copy(PIOD_WRITE_D, empty->page.address + empty->offset, zeros.data(), zeros.size()));
        }
        static_cast<void>(debugger.copy(PIOD_WRITE_D, page.address + slot, &routine, sizeof routine));
    }
    return findings;
}

} // namespace

SlotResult testSlot(const Game &game) {
    const pid_t id = game.process.id();
    const uint64_t address = game.address(addresses::acquireSlot);
    Page page = {.address = address / pageSize * pageSize, .before = std::vector<uint8_t>(pageSize)};
    const size_t slot = address - page.address;
    const std::optional<Mapping> mapping = mappingAt(id, address);
    if (!mapping || mapping->protection != readOnly || page.address < mapping->start || page.address + pageSize > mapping->end || slot % 8 != 0) {
        log("slot test: the memory of the slot is not as expected; nothing was done");
        return SlotResult::NotTried;
    }
    if (!game.process.readBytes(page.address, page.before) ||
        game.process.read<uint64_t>(address).value_or(0) != game.address(addresses::acquireRoutine)) {
        log("slot test: the slot does not hold the game's own routine; nothing was done");
        return SlotResult::NotTried;
    }
    const std::optional<EmptyPlace> empty = findEmptyPlace(game, *mapping, page);
    log("slot test: render slot ", Hex{address}, ", read-only data ", Hex{mapping->start}, " to ", Hex{mapping->end}, ", empty place ",
        Hex{empty ? empty->page.address + empty->offset : 0});
    log("slot test: about to attach, write the slot's own value, then 8 bytes to the empty place, and clean up");

    Attached debugger(id);
    const bool isStopped = debugger.isStopped();
    Findings findings;
    findings.error = debugger.error();
    if (isStopped) {
        findings = writeWhileStopped(debugger, page, slot, empty);
    }
    const bool isFree = debugger.release();
    log("slot test: attached ", isStopped ? "yes" : "NO", ", page as seen ", findings.isAsSeen ? "yes" : "NO", ", own value accepted ",
        findings.isAccepted ? "yes" : "NO", ", test bytes arrived ", findings.isArrived ? "yes" : "NO", ", error ", findings.error);
    log("slot test: page as before ", findings.isRestored ? "yes" : "NO", ", let go ", isFree ? "yes" : "NO");
    if (!isFree) {
        return SlotResult::NotReleased;
    }
    if (!isStopped) {
        return SlotResult::NotAttached;
    }
    if (!findings.isAsSeen) {
        return SlotResult::NotTried;
    }
    const std::optional<Mapping> after = mappingAt(id, address);
    log("slot test: protection afterwards ", after ? after->protection : -1, ", before ", mapping->protection);
    if (!findings.isRestored) {
        return SlotResult::NotRestored;
    }
    if (!findings.isAccepted) {
        return SlotResult::Refused;
    }
    if (!empty) {
        return SlotResult::Unproven;
    }
    return findings.isArrived ? SlotResult::Works : SlotResult::NoEffect;
}

} // namespace ol::loader

#endif
