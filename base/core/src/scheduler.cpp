#include "ol/scheduler.hpp"

#include "core/tasks.hpp"
#include "ol/game.hpp"
#include "ol/log.hpp"

namespace ol {

namespace {

struct Slot {
    detail::TaskWork work;
    Wait wait;
    Wait left;
    uint32_t number = 0;    /* 0 while it is free. Later tasks have higher ones */
    uint32_t startedIn = 0; /* the frame, which does not count: events start tasks just before they are updated */
    bool repeats = false;
    bool isDue = false;
};

Slot slots[Scheduler::mostTasks];
uint32_t lastNumber;
uint64_t lastClock;
bool wasFull;

Slot *find(uint32_t number) {
    for (Slot &slot : slots) {
        if (slot.number == number) {
            return &slot;
        }
    }
    return nullptr;
}

/* A longer gap is a pause or a loading screen. */
float secondsPassed() {
    constexpr float longest = 0.25F;
    constexpr float microsecond = 0.000001F;
    const uint64_t now = clockMicroseconds();
    if (now == 0) {
        return frameSeconds();
    }
    const float seconds = static_cast<float>(now - lastClock) * microsecond;
    lastClock = now;
    return seconds < longest ? seconds : longest;
}

void countDown(Slot &slot, float seconds) {
    slot.left.frames--;
    slot.left.seconds -= seconds;
    slot.isDue = slot.left.frames <= 0 && slot.left.seconds <= 0.0F;
}

/* Of the tasks that are due, the one that was started first. */
Slot *nextDue() {
    Slot *next = nullptr;
    for (Slot &slot : slots) {
        if (slot.number != 0 && slot.isDue && (!next || slot.number < next->number)) {
            next = &slot;
        }
    }
    return next;
}

/* Keeps to the pace: what this run was late is taken off the next wait. */
void waitAgain(Slot &slot) {
    const float left = slot.left.seconds + slot.wait.seconds;
    slot.left = {.frames = slot.wait.frames, .seconds = left > 0.0F ? left : 0.0F};
}

} // namespace

Task::operator bool() const {
    return number_ != 0 && find(number_) != nullptr;
}

void Task::cancel() {
    if (Slot *slot = number_ != 0 ? find(number_) : nullptr) {
        slot->number = 0;
    }
    number_ = 0;
}

Task Scheduler::start(const Wait &wait, bool repeats, const detail::TaskWork &work) {
    Slot *slot = find(0);
    if (!slot) {
        if (!wasFull) {
            log("[ol] there is no room for another task");
        }
        wasFull = true;
        return {};
    }
    *slot = {
        .work = work,
        .wait = wait,
        .left = wait,
        .number = ++lastNumber,
        .startedIn = frameNumber(),
        .repeats = repeats,
    };
    return Task(slot->number);
}

void resetTasks() {
    for (Slot &slot : slots) {
        slot.number = 0;
    }
    lastClock = clockMicroseconds();
    wasFull = false;
}

/* The work may start and cancel tasks, so the slot is ready for that before it runs. */
void updateTasks() {
    const float seconds = secondsPassed();
    for (Slot &slot : slots) {
        if (slot.number != 0 && slot.startedIn != frameNumber()) {
            countDown(slot, seconds);
        }
    }
    while (Slot *slot = nextDue()) {
        const detail::TaskWork work = slot->work;
        slot->isDue = false;
        if (slot->repeats) {
            waitAgain(*slot);
        } else {
            slot->number = 0;
        }
        work();
    }
}

} // namespace ol
