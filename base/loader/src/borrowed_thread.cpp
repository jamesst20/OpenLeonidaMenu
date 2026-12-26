/* Not in the builds that only look or need less. */
#if !defined(OL_CHECK_ONLY) || defined(OL_CODE_TEST) || defined(OL_HOOK_TEST)

#include "ol_loader/borrowed_thread.hpp"

#include <algorithm>

#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>

#include <ps5/kernel.h>

#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

constexpr int32_t stepTime = 2'000;

bool isSame(const reg &a, const reg &b) {
    return a.r_rip == b.r_rip && a.r_rsp == b.r_rsp && a.r_rbp == b.r_rbp && a.r_rax == b.r_rax && a.r_rbx == b.r_rbx &&
           a.r_rcx == b.r_rcx && a.r_rdx == b.r_rdx && a.r_rsi == b.r_rsi && a.r_rdi == b.r_rdi && a.r_r8 == b.r_r8 &&
           a.r_r9 == b.r_r9 && a.r_r10 == b.r_r10 && a.r_r11 == b.r_r11 && a.r_r12 == b.r_r12 && a.r_r13 == b.r_r13 &&
           a.r_r14 == b.r_r14 && a.r_r15 == b.r_r15;
}

} // namespace

/* The `syscall` instruction in the system's getpid, if that looks as it always did; or 0. */
uint64_t findSystemCall(const Game &game) {
    constexpr std::array<uint8_t, 12> expected = {0x48, 0xc7, 0xc0, 0x14, 0, 0, 0, 0x49, 0x89, 0xca, 0x0f, 0x05};
    constexpr uint64_t place = 10;
    const uint64_t function = game.process.systemFunction("getpid");
    const auto bytes = function == 0 ? std::nullopt : game.process.read<std::array<uint8_t, expected.size()>>(function);
    if (!bytes || *bytes != expected) {
        log("getpid at ", Hex{function}, " is not as expected");
        return 0;
    }
    return function + place;
}

bool isOwnEntry(pid_t id, uint64_t start, uint64_t size, int32_t protection) {
    return std::ranges::any_of(mappingsOf(id), [&](const Mapping &mapping) {
        return mapping.start == start && mapping.end == start + size && mapping.protection == protection;
    });
}

bool isUnmapped(pid_t id, uint64_t start, uint64_t size) {
    const std::vector<Mapping> mappings = mappingsOf(id);
    return !mappings.empty() && std::ranges::none_of(mappings, [&](const Mapping &mapping) {
        return mapping.start < start + size && mapping.end > start;
    });
}

bool BorrowedThread::find() {
    constexpr size_t mostTries = 12;
    constexpr int32_t patience = 250;
    std::vector<lwpid_t> candidates = {debugger_.stoppedThread()};
    for (const lwpid_t thread : debugger_.threads()) {
        if (thread != candidates.front()) {
            candidates.push_back(thread);
        }
    }
    for (size_t i = 0; i < std::min(candidates.size(), mostTries) && debugger_.isStopped(); i++) {
        tries_++;
        if (candidates[i] != 0 && debugger_.step(candidates[i], patience)) {
            thread_ = candidates[i];
            return true;
        }
    }
    return false;
}

bool BorrowedThread::holdOthers() {
    const std::vector<lwpid_t> threads = debugger_.threads();
    for (const lwpid_t thread : threads) {
        if (thread == thread_) {
            continue;
        }
        if (!debugger_.request(PT_SUSPEND, thread)) {
            return false;
        }
        held_.push_back(thread);
    }
    return !threads.empty();
}

bool BorrowedThread::save() {
    constexpr int64_t stepFlag = 0x100;
    if (!debugger_.request(PT_GETREGS, thread_, &saved_)) {
        return false;
    }
    saved_.r_rflags &= ~stepFlag;
    isSaved_ = true;
    debugger_.holdSignals();
    return true;
}

std::optional<uint64_t> BorrowedThread::call(int number, const std::array<uint64_t, 6> &values) {
    constexpr int64_t carry = 1;
    reg registers = saved_;
    registers.r_rip = static_cast<int64_t>(systemCall_);
    registers.r_rax = number;
    registers.r_rdi = static_cast<int64_t>(values[0]);
    registers.r_rsi = static_cast<int64_t>(values[1]);
    registers.r_rdx = static_cast<int64_t>(values[2]);
    registers.r_r10 = static_cast<int64_t>(values[3]);
    registers.r_r8 = static_cast<int64_t>(values[4]);
    registers.r_r9 = static_cast<int64_t>(values[5]);
    if (!run(registers, 1) || registers.r_rip != static_cast<int64_t>(systemCall_ + 2) || (registers.r_rflags & carry) != 0) {
        return std::nullopt;
    }
    return static_cast<uint64_t>(registers.r_rax);
}

uint64_t BorrowedThread::runAt(uint64_t address, uint64_t value, int32_t steps) {
    reg registers = saved_;
    registers.r_rip = static_cast<int64_t>(address);
    registers.r_rdi = static_cast<int64_t>(value);
    return run(registers, steps) ? static_cast<uint64_t>(registers.r_rip) : 0;
}

bool BorrowedThread::restore() {
    constexpr int32_t mostTries = 20;
    if (!isSaved_) {
        return true;
    }
    for (int32_t i = 0; i < mostTries; i++) {
        reg now = {};
        if (debugger_.isStopped() && debugger_.request(PT_SETREGS, thread_, &saved_) &&
            debugger_.request(PT_GETREGS, thread_, &now) && isSame(now, saved_)) {
            debugger_.request(PT_CLEARSTEP, thread_);
            return true;
        }
    }
    return false;
}

void BorrowedThread::freeOthers() {
    for (const lwpid_t thread : held_) {
        debugger_.request(PT_RESUME, thread);
    }
    held_.clear();
}

bool BorrowedThread::run(reg &registers, int32_t steps) {
    if (!debugger_.isStopped() || !debugger_.request(PT_SETREGS, thread_, &registers)) {
        return false;
    }
    for (int32_t i = 0; i < steps; i++) {
        if (!debugger_.step(thread_, stepTime)) {
            return false;
        }
    }
    return debugger_.request(PT_GETREGS, thread_, &registers);
}

uint64_t BorrowedThread::mapPages(uint64_t size) {
    return call(SYS_mmap, {0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, ~uint64_t{0}, 0}).value_or(0);
}

bool BorrowedThread::unmapPages(pid_t id, uint64_t start, uint64_t size) {
    return call(SYS_munmap, {start, size, 0, 0, 0, 0}) == 0 && isUnmapped(id, start, size);
}

bool writeWhileStopped(Attached &debugger, uint64_t address, std::span<const uint8_t> bytes) {
    constexpr size_t most = 0x10000;
    std::vector<uint8_t> part;
    std::vector<uint8_t> readBack;
    for (size_t at = 0; at < bytes.size(); at += most) {
        const auto wanted = bytes.subspan(at, std::min(most, bytes.size() - at));
        part.assign(wanted.begin(), wanted.end());
        readBack.assign(wanted.size(), 0xcc);
        if (!debugger.copy(PIOD_WRITE_D, address + at, part.data(), part.size()) ||
            !debugger.copy(PIOD_READ_D, address + at, readBack.data(), readBack.size()) ||
            !std::ranges::equal(readBack, wanted)) {
            return false;
        }
    }
    return true;
}

const char *makeExecutable(BorrowedThread &thread, pid_t id, uint64_t start, uint64_t size) {
    if (thread.call(SYS_mprotect, {start, size, PROT_READ, 0, 0, 0}) != 0) {
        return "the new code could not be made read-only";
    }
    if (!isOwnEntry(id, start, size, PROT_READ)) {
        return "the new code has no entry of its own";
    }
    log("the new code is in place; about to make it executable");
    if (kernel_mprotect(id, static_cast<intptr_t>(start), size, PROT_READ | PROT_EXEC) != 0 ||
        !isOwnEntry(id, start, size, PROT_READ | PROT_EXEC)) {
        return "the new code could not be made executable";
    }
    return nullptr;
}

const char *placeRoutine(Attached &debugger, BorrowedThread &thread, pid_t id, uint64_t page, const std::vector<uint8_t> &routine) {
    if (page % pageSize != 0 || routine.size() > pageSize) {
        return "the new memory is not at the start of a page";
    }
    if (!writeWhileStopped(debugger, page, routine)) {
        return "the routine could not be written";
    }
    return makeExecutable(thread, id, page, pageSize);
}

bool setSlot(Attached &debugger, uint64_t slot, uint64_t value) {
    constexpr int32_t mostTries = 5;
    for (int32_t i = 0; i < mostTries; i++) {
        uint64_t bytes = value;
        uint64_t now = 0;
        if (debugger.copy(PIOD_WRITE_D, slot, &bytes, sizeof bytes) && debugger.copy(PIOD_READ_D, slot, &now, sizeof now) &&
            now == value) {
            return true;
        }
    }
    return false;
}

} // namespace ol::loader

#endif
