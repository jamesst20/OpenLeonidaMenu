/* Only in the hook test build. Puts a routine in the controller slot for ten seconds. It passes the controller on
 * unchanged, takes the lock of the scripts and calls one native that only tells who the player is. Then the slot gets its
 * old value, and the memory of the routine goes when no thread is in it any more. The game runs in between, so each step
 * attaches on its own. */
#ifdef OL_HOOK_TEST

#include "ol_loader/hook_test.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include <sys/ptrace.h>
#include <unistd.h>

#include "ol_loader/attached.hpp"
#include "ol_loader/borrowed_thread.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/story.hpp"
#include "ol_loader/stub.hpp"
#include "ol_loader/verify.hpp"
#include "ol/native.hpp"

namespace ol::loader {

namespace {

static_assert(sizeof(PadProbe::context) >= sizeof(NativeContext) && offsetof(NativeContext, result) == 8);

struct Hook {
    uint64_t slot;
    uint64_t previous;
    uint64_t pages = 0; /* the routine, and then what it keeps */

    [[nodiscard]] uint64_t probe() const { return pages + pageSize; }
};

const char *placeProbe(Attached &debugger, BorrowedThread &thread, const Game &game, const Hook &hook) {
    const MachineCode routine = padProbe(hook.previous, hook.probe(), game.address(addresses::inventoryLock),
        game.address(addresses::lockEnter), game.build->entry(natives::playerHandle.index, game.base), game.address(addresses::lockLeave));
    if (const char *problem = placeRoutine(debugger, thread, game.process.id(), hook.pages, routine)) {
        return problem;
    }
    PadProbe probe = {};
    probe.context[0] = hook.probe() + sizeof(PadProbe); /* room for arguments, which it has none of */
    probe.context[1] = hook.probe() + offsetof(PadProbe, result);
    if (!debugger.copy(PIOD_WRITE_D, hook.probe(), &probe, sizeof probe)) {
        return "the data page could not be written";
    }
    uint64_t now = 0;
    if (!debugger.copy(PIOD_READ_D, hook.slot, &now, sizeof now) || now != hook.previous) {
        return "the slot has changed";
    }
    log("hook test: about to change the controller slot");
    return setSlot(debugger, hook.slot, hook.pages) ? nullptr : "the slot could not be changed";
}

Visit install(const Game &game, uint64_t systemCall, Hook &hook) {
    return visit(game, systemCall, [&](Attached &debugger, BorrowedThread &thread, Visit &result) -> const char * {
        hook.pages = thread.mapPages();
        if (hook.pages == 0) {
            return "the game got no new memory";
        }
        const char *problem = placeProbe(debugger, thread, game, hook);
        result.isHooked = problem == nullptr;
        if (problem) {
            /* The game has not gone on, so nothing can be in the routine yet. */
            uint64_t now = 0;
            const bool isRead = debugger.copy(PIOD_READ_D, hook.slot, &now, sizeof now);
            result.isHooked = !isRead || (now == hook.pages && !setSlot(debugger, hook.slot, hook.previous));
            result.isClean = !result.isHooked && thread.unmapPages(game.process.id(), hook.pages);
        }
        return problem;
    });
}

/* Only the slot, so this needs no thread. */
Visit unhook(const Game &game, const Hook &hook) {
    constexpr int32_t mostTries = 5;
    constexpr useconds_t pause = 200'000;
    Visit result;
    for (int32_t i = 0; i < mostTries; i++) {
        Attached debugger(game.process.id());
        const bool isDone = debugger.isStopped() && setSlot(debugger, hook.slot, hook.previous);
        result.isFree = debugger.release();
        result.isHooked = !isDone;
        result.problem = isDone ? nullptr : "the slot could not be put back";
        if (isDone || !result.isFree) {
            break;
        }
        usleep(pause);
    }
    return result;
}

/* Whether a thread is in the routine, or has called something from it and will come back. */
bool isInUse(Attached &debugger, const Hook &hook, PadProbe &probe) {
    if (!debugger.copy(PIOD_READ_D, hook.probe(), &probe, sizeof probe) || probe.inside != 0) {
        return true;
    }
    const std::vector<lwpid_t> threads = debugger.threads();
    return threads.empty() || std::ranges::any_of(threads, [&](lwpid_t thread) {
        reg registers = {};
        const bool isRead = debugger.request(PT_GETREGS, thread, &registers);
        const auto at = static_cast<uint64_t>(registers.r_rip);
        return !isRead || (at >= hook.pages && at < hook.pages + pageSize);
    });
}

/* `last` gets the final numbers, also when they cannot be read while the game runs. */
Visit removeRoutine(const Game &game, uint64_t systemCall, const Hook &hook, PadProbe &last) {
    return visit(game, systemCall, [&](Attached &debugger, BorrowedThread &thread, Visit &result) -> const char * {
        result.isClean = !isInUse(debugger, hook, last) && thread.unmapPages(game.process.id(), hook.pages);
        return result.isClean ? nullptr : "the memory of the routine is in use or could not be given back";
    });
}

/* Looks at the routine's numbers while the game runs. Ends early when it does not go on. */
struct Seen {
    PadProbe last = {};
    bool isRead = true;
    bool isStuck = false;
};

Seen watch(const Game &game, const Hook &hook) {
    constexpr int32_t looks = 40;
    constexpr int32_t looksPerLine = 4;
    constexpr int32_t mostStill = 8; /* 2 seconds */
    constexpr useconds_t pause = 250'000;
    Seen seen;
    int32_t still = 0;
    for (int32_t i = 1; i <= looks && !game.process.isGone(); i++) {
        usleep(pause);
        const auto now = game.process.read<PadProbe>(hook.probe());
        if (!now) {
            seen.isRead = false;
            continue;
        }
        seen.isRead = true;
        still = now->calls == seen.last.calls || now->rounds == seen.last.rounds ? still + 1 : 0;
        seen.last = *now;
        if (i % looksPerLine == 0 || still == mostStill) {
            log("hook test: ", now->calls, " calls, ", now->rounds, " answers, stage ", now->stage, ", inside ", now->inside, ", player ",
                Hex{now->last[0]}, " ", Hex{now->last[1]});
        }
        if (still == mostStill) {
            seen.isStuck = true;
            break;
        }
    }
    return seen;
}

} // namespace

HookResult testHook(const Game &game) {
    constexpr useconds_t rest = 1'500'000; /* for threads that are still in the routine */
    const uint64_t systemCall = findSystemCall(game);
    Hook hook = {.slot = game.address(addresses::padSlot), .previous = 0};
    hook.previous = game.process.readPointer(hook.slot);
    if (systemCall == 0 || mappingsOf(game.process.id()).empty()) {
        log("hook test: something it needs is missing; nothing was done");
        return HookResult::NotTried;
    }
    if (isInImage(game.base, hook.previous) || !isImportLoaded(hook.previous, game.base, game.address(addresses::padStub))) {
        log("hook test: the controller slot holds ", Hex{hook.previous}, ", which is not a routine of the system; nothing was done");
        return HookResult::NotTried;
    }
    if (game.process.readPointer(game.address(addresses::playerPed)) == 0 || !isStoryHudLoaded(game)) {
        log("hook test: not in story mode; nothing was done");
        return HookResult::NotTried;
    }
    log("hook test: controller slot ", Hex{hook.slot}, " holds ", Hex{hook.previous});
    log("hook test: about to attach, put the routine in and let the game go on");
    const Visit start = install(game, systemCall, hook);
    if (!start.isRestored) {
        log("hook test: the borrowed thread could NOT be put back: ", start.problem ? start.problem : "after the change");
        return HookResult::NotRestored;
    }
    log("hook test: routine at ", Hex{hook.pages}, ", in use ", start.isHooked ? "yes" : "NO", ", let go ", start.isFree ? "yes" : "NO");
    if (!start.isFree) {
        return HookResult::NotReleased;
    }
    if (start.problem) {
        log("hook test: ", start.problem, ", memory given back ", start.isClean ? "yes" : "NO");
        return start.isHooked ? HookResult::NotUnhooked : start.isClean ? HookResult::Failed : HookResult::LeftOver;
    }

    notify("Hook test 2/3: our code runs. Move around for 10 seconds.");
    const Seen seen = watch(game, hook);
    if (game.process.isGone()) {
        log("hook test: the game is GONE");
        return HookResult::Stuck;
    }
    log("hook test: about to put the slot back");
    const Visit end = unhook(game, hook);
    log("hook test: slot put back ", end.isHooked ? "NO" : "yes", ", let go ", end.isFree ? "yes" : "NO");
    if (!end.isFree) {
        return HookResult::NotReleased;
    }
    if (end.isHooked) {
        return HookResult::NotUnhooked;
    }
    notify("Hook test 3/3: hook removed, cleaning up.");
    usleep(rest);
    PadProbe last = seen.last;
    const Visit cleaning = removeRoutine(game, systemCall, hook, last);
    log("hook test: at the end ", last.calls, " calls, ", last.rounds, " answers, stage ", last.stage, ", inside ", last.inside, ", player ",
        Hex{last.last[0]}, " ", Hex{last.last[1]});
    if (!cleaning.isRestored) {
        log("hook test: the borrowed thread could NOT be put back while cleaning up");
        return HookResult::NotRestored;
    }
    log("hook test: memory given back ", !cleaning.problem ? "yes" : "NO: ", cleaning.problem ? cleaning.problem : "", ", let go ",
        cleaning.isFree ? "yes" : "NO");
    if (!cleaning.isFree) {
        return HookResult::NotReleased;
    }
    if (seen.isStuck && last.calls != 0) {
        return HookResult::Stuck;
    }
    if (last.calls == 0) {
        return HookResult::NotCalled;
    }
    if (last.rounds == 0 || last.last[0] == 0) {
        return HookResult::NoAnswer;
    }
    return cleaning.problem ? HookResult::LeftOver : HookResult::Works;
}

} // namespace ol::loader

#endif
