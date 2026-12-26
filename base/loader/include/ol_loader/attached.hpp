#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <sys/types.h>

namespace ol::loader {

struct Mapping {
    uint64_t start;
    uint64_t end;
    int32_t protection;
};

/* The memory of a process as the system lists it, or nothing. */
std::vector<Mapping> mappingsOf(pid_t id);

/* Attached to a process as its debugger for as long as this exists. Lets go at the end, whatever happened. */
class Attached {
  public:
    explicit Attached(pid_t id);
    Attached(const Attached &) = delete;
    Attached &operator=(const Attached &) = delete;
    ~Attached() { release(); }

    [[nodiscard]] bool isStopped() const { return isStopped_; }
    [[nodiscard]] int error() const { return error_; }

    /* `operation` is one of PIOD_*. */
    [[nodiscard]] bool copy(int operation, uint64_t address, void *bytes, size_t size);

    /* A debugger call for the process or one of its threads. */
    bool request(int request, pid_t target, void *address = nullptr, int data = 0);

    /* The threads, or nothing. */
    [[nodiscard]] std::vector<lwpid_t> threads();

    /* The thread that stopped last, or 0. */
    [[nodiscard]] lwpid_t stoppedThread();

    /* Lets the process go on until this thread has run one instruction in its own code. When that takes too long, the
     * process is stopped again and the thread is as it would be without this. Signals of the game are passed on. */
    [[nodiscard]] bool step(lwpid_t thread, int32_t milliseconds);

    /* From now on the threads run with registers that are not their own. A fault then is not the game's, and its other
     * signals wait until it is free. */
    void holdSignals() { isHoldingSignals_ = true; }

    /* Whether the process is free again. */
    bool release();

    /* For when it must not go on. The system ends it together with this program. */
    void keepForever() { isKept_ = true; }

  private:
    /* The signal it stopped with, or 0. */
    int waitForStop(int32_t milliseconds);

    /* Whether the step of a thread is done but was not reported yet. */
    bool isTrapDue(lwpid_t thread);

    pid_t id_;
    int error_ = 0;
    int signal_ = 0; /* the game gets it when it goes on */
    std::vector<int> later_;
    bool isHoldingSignals_ = false;
    bool isAttached_ = false;
    bool isStopped_ = false;
    bool isStopDue_ = false; /* a stop was asked for and has not come yet */
    bool isKept_ = false;
};

} // namespace ol::loader
