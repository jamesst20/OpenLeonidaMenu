#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <machine/reg.h>
#include <sys/types.h>

#include "ol_loader/attached.hpp"
#include "ol_loader/game.hpp"

namespace ol::loader {

constexpr uint64_t pageSize = 0x4000; /* of the console's memory mappings */

/* The `syscall` instruction in the system's getpid, if that looks as it always did; or 0. */
uint64_t findSystemCall(const Game &game);

/* Whether the system lists exactly these pages, with this protection. A change of protection is for a whole entry of that
 * list, so it must not hold anything else. */
bool isOwnEntry(pid_t id, uint64_t start, uint64_t size, int32_t protection);

/* Whether nothing of these pages is listed. */
bool isUnmapped(pid_t id, uint64_t start, uint64_t size);

/* One thread of the stopped game, with all others held. */
class BorrowedThread {
  public:
    BorrowedThread(Attached &debugger, uint64_t systemCall) : debugger_(debugger), systemCall_(systemCall) {}

    /* Finds a thread that is not asleep in the system, as its registers would change under our hands. The game goes on
     * during the search. */
    bool find();
    bool holdOthers();
    bool save();

    /* The result of a system call, or nothing if it failed. It is one single step, so the stack is not used. */
    std::optional<uint64_t> call(int number, const std::array<uint64_t, 6> &values);

    /* New pages that can be read and written, or 0. */
    uint64_t mapPages(uint64_t size = 2 * pageSize);
    bool unmapPages(pid_t id, uint64_t start, uint64_t size = 2 * pageSize);

    /* Runs some instructions with one value for them. Returns where it is then, or 0. */
    uint64_t runAt(uint64_t address, uint64_t value, int32_t steps);

    /* Whether the thread is as it was. */
    bool restore();

    /* Letting go of the game frees them as well. */
    void freeOthers();

    [[nodiscard]] size_t tries() const { return tries_; }
    [[nodiscard]] lwpid_t thread() const { return thread_; }

  private:
    bool run(reg &registers, int32_t steps);

    Attached &debugger_;
    uint64_t systemCall_;
    lwpid_t thread_ = 0;
    size_t tries_ = 0;
    std::vector<lwpid_t> held_;
    reg saved_ = {};
    bool isSaved_ = false;
};

/* Reads everything back. */
bool writeWhileStopped(Attached &debugger, uint64_t address, std::span<const uint8_t> bytes);

/* Makes the first part of new memory executable, never while it can be written. Returns what went wrong, or nullptr. */
const char *makeExecutable(BorrowedThread &thread, pid_t id, uint64_t start, uint64_t size);

/* Writes a routine to the first of two new pages and makes only that page executable. */
const char *placeRoutine(Attached &debugger, BorrowedThread &thread, pid_t id, uint64_t page, const std::vector<uint8_t> &routine);

/* Changes a pointer in the game's data, also where the game may only read. */
bool setSlot(Attached &debugger, uint64_t slot, uint64_t value);

/* What one visit to the stopped game led to. */
struct Visit {
    const char *problem = nullptr;
    bool isFree = true;
    bool isRestored = true; /* the borrowed thread */
    bool isClean = true;    /* no memory of ours is left */
    bool isHooked = false;
};

/* Attaches and borrows a thread. `work` returns what went wrong, or nullptr. */
template <typename Work> Visit visit(const Game &game, uint64_t systemCall, Work work) {
    Visit result;
    Attached debugger(game.process.id());
    if (!debugger.isStopped()) {
        result.problem = "could not attach";
        result.isFree = debugger.release();
        return result;
    }
    BorrowedThread thread(debugger, systemCall);
    if (!thread.find()) {
        result.problem = "no thread could be borrowed";
    } else if (!thread.holdOthers()) {
        result.problem = "the other threads could not be held";
    } else if (!thread.save()) {
        result.problem = "the registers could not be read";
    } else {
        result.problem = work(debugger, thread, result);
    }
    result.isRestored = thread.restore();
    if (!result.isRestored) {
        debugger.keepForever();
        return result;
    }
    thread.freeOthers();
    result.isFree = debugger.release();
    return result;
}

} // namespace ol::loader
