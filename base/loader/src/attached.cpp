/* Not in the build that only looks. */
#if !defined(OL_CHECK_ONLY) || defined(OL_WRITE_TEST) || defined(OL_CODE_TEST) || defined(OL_SLOT_TEST) || defined(OL_HOOK_TEST)

#include "ol_loader/attached.hpp"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <iterator>

#include <sys/ptrace.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ol::loader {

namespace {

constexpr int32_t stopTime = 2'000;

/* The part up to the signals, as a newer system may have less or more after them. */
constexpr int infoSize = offsetof(ptrace_lwpinfo, pl_siginfo);

caddr_t whereItIs() {
    return reinterpret_cast<caddr_t>(1);
}

} // namespace

std::vector<Mapping> mappingsOf(pid_t id) {
    constexpr int kind = 32; /* KERN_PROC_VMMAP */
    constexpr size_t smallest = 136;
    int query[] = {CTL_KERN, KERN_PROC, kind, id};
    size_t size = 0;
    if (sysctl(query, std::size(query), nullptr, &size, nullptr, 0) != 0 || size == 0) {
        return {};
    }
    std::vector<uint8_t> records(size + (size / 4) + 0x2000);
    size = records.size();
    if (sysctl(query, std::size(query), records.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    std::vector<Mapping> mappings;
    for (size_t at = 0; at + smallest <= size;) {
        int32_t length = 0;
        Mapping mapping = {};
        std::memcpy(&length, &records[at], sizeof length);
        std::memcpy(&mapping.start, &records[at + 8], sizeof mapping.start);
        std::memcpy(&mapping.end, &records[at + 16], sizeof mapping.end);
        std::memcpy(&mapping.protection, &records[at + 56], sizeof mapping.protection);
        if (length < static_cast<int32_t>(smallest)) {
            break;
        }
        mappings.push_back(mapping);
        at += static_cast<size_t>(length);
    }
    return mappings;
}

Attached::Attached(pid_t id) : id_(id) {
    isAttached_ = request(PT_ATTACH, id_);
    isStopDue_ = isAttached_; /* attaching asks for one */
    const int stop = isAttached_ ? waitForStop(stopTime) : 0;
    isStopped_ = stop != 0;
    if (stop == SIGSTOP) {
        isStopDue_ = false;
    } else {
        signal_ = stop;
    }
}

bool Attached::request(int request, pid_t target, void *address, int data) {
    const bool isDone = ptrace(request, target, static_cast<caddr_t>(address), data) == 0;
    error_ = isDone ? 0 : errno;
    return isDone;
}

bool Attached::copy(int operation, uint64_t address, void *bytes, size_t size) {
    ptrace_io_desc order = {
        .piod_op = operation, .piod_offs = reinterpret_cast<void *>(address), .piod_addr = bytes, .piod_len = size};
    return request(PT_IO, id_, &order) && order.piod_len == size;
}

std::vector<lwpid_t> Attached::threads() {
    const int count = static_cast<int>(ptrace(PT_GETNUMLWPS, id_, nullptr, 0));
    if (count <= 0) {
        error_ = errno;
        return {};
    }
    std::vector<lwpid_t> ids(static_cast<size_t>(count));
    const int filled = static_cast<int>(ptrace(PT_GETLWPLIST, id_, reinterpret_cast<caddr_t>(ids.data()), count));
    if (filled != count) {
        error_ = errno;
        return {};
    }
    return ids;
}

lwpid_t Attached::stoppedThread() {
    ptrace_lwpinfo info = {};
    return request(PT_LWPINFO, id_, &info, infoSize) ? info.pl_lwpid : 0;
}

bool Attached::isTrapDue(lwpid_t thread) {
    ptrace_lwpinfo info = {};
    return request(PT_LWPINFO, thread, &info, infoSize) && sigismember(&info.pl_siglist, SIGTRAP) == 1;
}

int Attached::waitForStop(int32_t milliseconds) {
    using Clock = std::chrono::steady_clock;
    constexpr useconds_t pause = 100;
    const auto end = Clock::now() + std::chrono::milliseconds(milliseconds);
    do {
        int status = 0;
        const pid_t changed = waitpid(id_, &status, WNOHANG);
        if (changed == id_) {
            if (WIFSTOPPED(status)) {
                return WSTOPSIG(status);
            }
            isAttached_ = false; /* it has ended */
            return 0;
        }
        if (changed < 0) {
            error_ = errno;
            return 0;
        }
        usleep(pause);
    } while (Clock::now() < end);
    return 0;
}

bool Attached::step(lwpid_t thread, int32_t milliseconds) {
    constexpr int32_t mostStops = 50;
    bool isLate = false;
    for (int32_t i = 0; i < mostStops && isStopped_; i++) {
        /* Going on is always for the thread that stopped last. For another one the step is set separately. */
        const bool isLast = stoppedThread() == thread;
        const bool isGoing = isLate ? request(PT_CONTINUE, id_, whereItIs(), signal_)
                             : isLast ? request(PT_STEP, id_, whereItIs(), signal_)
                                      : request(PT_SETSTEP, thread) && request(PT_CONTINUE, id_, whereItIs(), signal_);
        if (!isGoing) {
            return false;
        }
        isStopped_ = false;
        signal_ = 0;
        int stop = waitForStop(isLate ? stopTime : milliseconds);
        if (stop == 0 && isAttached_ && !isLate) {
            isLate = true;
            isStopDue_ = kill(id_, SIGSTOP) == 0;
            stop = waitForStop(stopTime);
        }
        if (stop == 0) {
            return false;
        }
        isStopped_ = true;
        if (stop == SIGTRAP && stoppedThread() == thread) {
            return true;
        }
        if (stop == SIGSTOP && isStopDue_) {
            isStopDue_ = false;
            if (isLate) {
                request(PT_CLEARSTEP, thread);
                if (!isTrapDue(thread)) {
                    return false;
                }
            }
        } else if (stop == SIGTRAP) {
            /* From a step that came late. The game must not get it, as it would end. */
        } else if (!isHoldingSignals_) {
            signal_ = stop;
        } else if (stop == SIGSEGV || stop == SIGBUS || stop == SIGILL || stop == SIGFPE) {
            error_ = stop;
            return false;
        } else {
            later_.push_back(stop);
        }
    }
    return false;
}

bool Attached::release() {
    constexpr int32_t mostTries = 100;
    constexpr useconds_t pause = 5'000;
    if (isAttached_ && !isKept_ && !isStopped_) { /* it can only be let go while it stands still */
        isStopDue_ = kill(id_, SIGSTOP) == 0;
        isStopped_ = waitForStop(stopTime) != 0;
    }
    for (int32_t i = 0; isAttached_ && !isKept_ && i < mostTries; i++) {
        if (request(PT_DETACH, id_, nullptr, signal_)) {
            isAttached_ = false;
            for (const int signal : later_) {
                kill(id_, signal);
            }
            if (isStopDue_) {
                kill(id_, SIGCONT); /* takes back the stop */
                isStopDue_ = false;
            }
        } else {
            usleep(pause);
        }
    }
    return !isAttached_;
}

} // namespace ol::loader

#endif
