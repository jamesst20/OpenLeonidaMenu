/* Only in the write test build. Writes 16 bytes to the unused end of the game's data as an attached debugger, reads them
 * back and puts the zeros back. The game stands still while this is attached, which should be a few milliseconds. It uses
 * no other way to write, also when this one fails. (The debugger call without attaching, mdbg_copyin, was tried first: the
 * system refuses it on 14.42.) */
#ifdef OL_WRITE_TEST

#include "ol_loader/write_test.hpp"

#include <algorithm>
#include <array>
#include <optional>

#include <sys/ptrace.h>
#include <sys/types.h>
#include <unistd.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#include "ol_loader/attached.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

constexpr size_t roomSize = 0x100;
constexpr size_t testSize = 16;
constexpr uint8_t untouched = 0xcc;
using Room = std::array<uint8_t, roomSize>;
using TestBytes = std::array<uint8_t, testSize>;

/* The last 256 bytes of the program's memory, if that can be read and written and is as long as the system says. */
std::optional<uint64_t> findRoom(const Game &game) {
    constexpr int32_t readAndWrite = 3;
    dynlib_obj_t program = {};
    if (kernel_dynlib_obj(game.process.id(), 0, &program) != 0 || uint64_t(program.mapbase) != game.base) {
        log("write test: no record of the program");
        return std::nullopt;
    }
    const uint64_t wantedEnd = game.base + uint64_t(program.mapsize);
    for (const Mapping &mapping : mappingsOf(game.process.id())) {
        if (mapping.end == wantedEnd && mapping.start > game.base && mapping.end - mapping.start >= roomSize &&
            mapping.protection == readAndWrite) {
            return mapping.end - roomSize;
        }
    }
    log("write test: the end of the program is not plain data here");
    return std::nullopt;
}

bool readRoom(const Game &game, uint64_t address, Room &room) {
    room.fill(untouched);
    return mdbg_copyout(game.process.id(), static_cast<intptr_t>(address), room.data(), room.size()) == 0;
}

bool isEmpty(const Room &room) {
    return std::ranges::all_of(room, [](uint8_t byte) { return byte == 0; });
}

/* Whether the room has these bytes at the start and zeros after them. */
bool hasOnly(const Room &room, const TestBytes &bytes) {
    return std::equal(bytes.begin(), bytes.end(), room.begin()) &&
           std::all_of(room.begin() + testSize, room.end(), [](uint8_t byte) { return byte == 0; });
}

} // namespace

WriteResult testWrite(const Game &game) {
    constexpr int32_t looks = 5;
    constexpr useconds_t pause = 400'000;
    constexpr TestBytes pattern = {'L', 'e', 'o', 'n', 'i', 'd', 'a', 'P', 'r', 'o', ' ', 't', 'e', 's', 't', '1'};
    constexpr TestBytes zeros = {};

    const std::optional<uint64_t> address = findRoom(game);
    if (!address) {
        return WriteResult::NotTried;
    }
    log("write test: room at ", Hex{*address});
    Room room;
    for (int32_t i = 0; i < looks; i++) {
        if (!readRoom(game, *address, room) || !isEmpty(room)) {
            log("write test: the room is in use or cannot be read; nothing was written");
            return WriteResult::NotTried;
        }
        usleep(pause);
    }
    log("write test: the room stayed empty for 2 seconds");

    /* Nothing goes to the log while the game stands still, as that would only make it longer. */
    log("write test: about to attach, write 16 bytes, read them, put the zeros back and let go");
    TestBytes zerosToWrite = zeros;
    TestBytes bytesToWrite = pattern;
    Attached debugger(game.process.id());
    const bool isStopped = debugger.isStopped();
    const int attachError = debugger.error();
    bool isWritten = false;
    bool isRead = false;
    int writeError = 0;
    Room during = {};
    if (isStopped) {
        isWritten = debugger.copy(PIOD_WRITE_D, *address, bytesToWrite.data(), testSize);
        writeError = debugger.error();
        isRead = debugger.copy(PIOD_READ_D, *address, during.data(), during.size());
        for (int32_t i = 0; i < looks && isWritten; i++) {
            if (debugger.copy(PIOD_WRITE_D, *address, zerosToWrite.data(), testSize)) {
                break;
            }
        }
    }
    const bool isFree = debugger.release();
    log("write test: attached ", isStopped ? "yes" : "NO", " (error ", attachError, "), written ", isWritten ? "yes" : "NO", " (error ",
        writeError, "), let go ", isFree ? "yes" : "NO");
    if (!isFree) {
        return WriteResult::NotReleased;
    }
    const bool isThere = isRead && hasOnly(during, pattern);
    log("write test: read back while attached: ", isThere ? "the new bytes are there" : !isRead ? "could not read" : "NOT the new bytes");
    const bool isClean = readRoom(game, *address, room) && isEmpty(room);
    log("write test: afterwards the room is ", isClean ? "clean" : "NOT CLEAN");
    if (!isClean) {
        return WriteResult::NotRestored;
    }
    if (!isStopped) {
        return WriteResult::NotAttached;
    }
    return isThere ? WriteResult::Works : WriteResult::NoEffect;
}

} // namespace ol::loader

#endif
