/* Only in the code test build. Borrows a thread of the game for a moment while all others are held. The thread asks the
 * system for two new pages, runs two instructions there, gives the pages back and gets its registers back. The game's own
 * code and data are neither read nor written, no memory is ever writable and executable at once, and the only protection
 * that is changed is that of the new page. */
#ifdef OL_CODE_TEST

#include "ol_loader/code_test.hpp"

#include <array>

#include <sys/ptrace.h>


#include "ol_loader/attached.hpp"
#include "ol_loader/borrowed_thread.hpp"
#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

constexpr uint64_t answer = 0x4c656f6e69646150; /* "LeonidaP" */

/* mov rax, answer; mov [rdi], rax; and a loop that is never reached. */
constexpr std::array<uint8_t, 15> routine = {0x48, 0xb8, 0x50, 0x61, 0x64, 0x69, 0x6e, 0x6f, 0x65, 0x4c, 0x48, 0x89, 0x07, 0xeb, 0xfe};
constexpr uint64_t routineEnd = 13;
constexpr int32_t routineSteps = 2;

/* Everything between getting the two pages and giving them back. Returns what went wrong, or nullptr. */
const char *runRoutine(Attached &debugger, BorrowedThread &thread, pid_t id, uint64_t code) {
    const uint64_t data = code + pageSize;
    if (const char *problem = placeRoutine(debugger, thread, id, code, {routine.begin(), routine.end()})) {
        return problem;
    }
    uint64_t number = 1;
    if (!debugger.copy(PIOD_READ_D, data, &number, sizeof number) || number != 0) {
        return "the data page is not empty";
    }
    log("code test: about to run it");
    notify("Code test 3/4: page is executable, running it.");
    const uint64_t end = thread.runAt(code, data, routineSteps);
    if (end != code + routineEnd) {
        return "the routine did not run to its end";
    }
    if (!debugger.copy(PIOD_READ_D, data, &number, sizeof number) || number != answer) {
        return "the routine ran but its number is not there";
    }
    return nullptr;
}

} // namespace

CodeResult testCode(const Game &game) {
    const pid_t id = game.process.id();
    const uint64_t systemCall = findSystemCall(game);
    if (systemCall == 0 || mappingsOf(id).empty()) {
        log("code test: something it needs is missing; nothing was done");
        return CodeResult::NotTried;
    }
    log("code test: system call at ", Hex{systemCall});
    log("code test: about to attach and borrow a thread");
    notify("Code test 1/4: pausing the game.");

    Attached debugger(id);
    if (!debugger.isStopped()) {
        const int error = debugger.error();
        const bool isFree = debugger.release();
        log("code test: could not attach, error ", error, ", let go ", isFree ? "yes" : "NO");
        return isFree ? CodeResult::Failed : CodeResult::NotReleased;
    }
    BorrowedThread thread(debugger, systemCall);
    const char *problem = nullptr;
    uint64_t pages = 0;
    bool isClean = true;
    int error = 0;
    if (!thread.find()) {
        problem = "no thread could be borrowed";
    } else if (!thread.holdOthers()) {
        problem = "the other threads could not be held";
    } else if (!thread.save()) {
        problem = "the registers could not be read";
    } else {
        pages = thread.mapPages();
        if (pages == 0) {
            problem = "the game got no new memory";
        } else {
            problem = runRoutine(debugger, thread, id, pages);
            error = problem ? debugger.error() : 0;
            isClean = thread.unmapPages(id, pages);
        }
    }
    if (pages == 0) {
        error = debugger.error();
    }
    const bool isRestored = thread.restore();
    if (!isRestored) {
        debugger.keepForever();
        log("code test: the thread could NOT be put back (", problem ? problem : "after the test", "), error ", error);
        return CodeResult::NotRestored;
    }
    thread.freeOthers();
    const bool isFree = debugger.release();

    log("code test: thread ", thread.thread(), " after ", thread.tries(), " tries, new memory at ", Hex{pages}, ", error or signal ", error);
    log("code test: ", problem ? problem : "the routine ran and its number is there");
    log("code test: memory given back ", isClean ? "yes" : "NO", ", thread put back yes, let go ", isFree ? "yes" : "NO");
    if (!isFree) {
        return CodeResult::NotReleased;
    }
    notify("Code test 4/4: game goes on. Watching it for 10 seconds.");
    if (!isClean) {
        return CodeResult::NotCleaned;
    }
    return problem ? CodeResult::Failed : CodeResult::Works;
}

} // namespace ol::loader

#endif
