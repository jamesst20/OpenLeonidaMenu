#pragma once

#include "ol/types.hpp"

/*
 * Runs something later, or again and again:
 *
 *     Scheduler::later({.seconds = 5.0F}, [vehicle] { vehicle.explode(); });
 *     Scheduler::every({.frames = 30}, [] { Player::current().heal(); });
 *
 * - Tasks run on the game's script thread, like a feature's `frame` and just before it, so they may call natives.
 * - Time only passes while the player is in control. A loading screen stops it, and the tasks go on afterwards. What
 *   they remember may be gone by then: an Entity that is gone ignores what you do to it.
 * - Loading the menu again forgets all tasks. Start one that should always run in a feature's `init`.
 */

namespace ol {

namespace detail {

class TaskWork;

} // namespace detail

/* How long to wait. Give one of the two. With both, the longer one counts. */
struct Wait {
    int32_t frames = 0;   /* 1 is the next frame, and so is 0 */
    float seconds = 0.0F; /* real ones, also in slow motion */
};

/* Something that was started with the Scheduler. Keep it to cancel it, or let it go: the task runs anyway.
 *
 *     Task blinking;
 *
 *     blinking = Scheduler::every({.seconds = 0.5F}, blink);
 *     blinking.cancel();
 */
class Task {
  public:
    constexpr Task() = default;

    /* Whether it is still going to run. */
    explicit operator bool() const;

    /* A task may also cancel itself. One that is over ignores this. */
    void cancel();

  private:
    friend class Scheduler;
    explicit constexpr Task(uint32_t number) : number_(number) {}

    uint32_t number_ = 0;
};

class Scheduler {
  public:
    /* All features share this room. When it is full, nothing starts, and you get an empty task:
     *
     *     if (!Scheduler::later({.seconds = 5.0F}, land)) {
     *         showHelp("Too much is going on. Try again.");
     *     }
     */
    static constexpr int32_t mostTasks = 32;

    /* Runs a function or a lambda once. A lambda may remember a few things by value, such as [vehicle]. Do not use [&]:
     * what it stands for is gone when the task runs. */
    template <typename Work> static Task later(const Wait &wait, Work work);

    /* Runs it again and again, for the first time after one wait, until you cancel it. */
    template <typename Work> static Task every(const Wait &wait, Work work);

  private:
    static Task start(const Wait &wait, bool repeats, const detail::TaskWork &work);
};

/* --- How a task remembers what to run -------------------------------------------------------- */

namespace detail {

/* There is no memory to ask for, so a lambda is copied into the task. */
class TaskWork {
  public:
    static constexpr size_t mostBytes = 32;

    constexpr TaskWork() = default;

    template <typename Work>
    explicit TaskWork(const Work &work) : run_([](const void *kept) { (*static_cast<const Work *>(kept))(); }) {
        static_assert(sizeof(Work) <= mostBytes, "a task can remember 32 bytes, such as two entities or two positions");
        static_assert(__is_trivially_copyable(Work), "a task can only remember plain values, such as an entity");
        __builtin_memcpy(kept_, static_cast<const void *>(&work), sizeof work);
    }

    void operator()() const { run_(kept_); }

  private:
    alignas(16) uint8_t kept_[mostBytes] = {};
    void (*run_)(const void *kept) = nullptr;
};

} // namespace detail

template <typename Work> Task Scheduler::later(const Wait &wait, Work work) {
    return start(wait, false, detail::TaskWork(work));
}

template <typename Work> Task Scheduler::every(const Wait &wait, Work work) {
    return start(wait, true, detail::TaskWork(work));
}

} // namespace ol
