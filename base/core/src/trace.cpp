#include "ol/trace.hpp"

#include "core/atomic.hpp"
#include "core/host.hpp"
#include "core/trace_box.hpp"
#include "ol/native.hpp"

#if OL_TRACE >= 1 /* a usual build has nothing of this file */

namespace ol::trace {

namespace {

using Record = TraceBox::Record;

/* What a place in the code did last, and how often in a row. */
struct Seen {
    uint64_t place;
    uint64_t what;
    uint32_t times;
    uint32_t frame; /* of the last time */
};

constexpr uint32_t seenCount = 1024;

Seen seen[seenCount];
uint32_t listeners; /* as many as the last time */
Gate gate;

/* Only while a program listens, so that nothing is kept for nobody. */
SharedBlock *listenedTo() {
    const Host *const table = host();
    SharedBlock *const shared = table ? table->shared : nullptr;
    return shared && shared->magic == SharedBlock::expectedMagic && shared->api.listeners != 0 ? shared : nullptr;
}

uint64_t mixed(uint64_t number) {
    number ^= number >> 33;
    number *= 0xff51afd7ed558ccd;
    return number ^ (number >> 33);
}

uint64_t hashOf(const void *data, size_t size) {
    constexpr size_t most = 256;
    const auto *const bytes = static_cast<const uint8_t *>(data);
    uint64_t hash = 0xcbf29ce484222325;
    for (size_t i = 0; i < size && i < most; i++) {
        hash = (hash ^ bytes[i]) * 0x100000001b3;
    }
    return hash;
}

/*
 * A feature that is on does the same in every frame, which would drown everything else. So the same thing from the
 * same place is told the first time, and then the 2nd, 4th, 8th time and so on. Something else from that place starts
 * anew. So does the same thing after a while without it: what happens now and then is told each time. And a program
 * that starts to listen hears everything from the first time on. Two places can share a slot; then both are told more
 * often, never less.
 */
uint32_t timesToTell(const SharedBlock &shared, uint64_t place, uint64_t what) {
    constexpr uint32_t quiet = 300; /* frames, about ten seconds */
    const uint32_t frame = shared.api.gameFrames;
    if (const uint32_t now = shared.api.listeners; now != listeners) {
        if (now > listeners) {
            for (Seen &each : seen) {
                each = {};
            }
        }
        listeners = now;
    }
    Seen &last = seen[mixed(place) % seenCount];
    if (last.place != place || last.what != what || frame - last.frame > quiet) {
        last = {.place = place, .what = what, .times = 0};
    }
    last.frame = frame;
    last.times++;
    return (last.times & (last.times - 1)) == 0 ? last.times : 0;
}

/* An entity comes as two numbers. The first one is the same for all of them, and no pointer or small number. */
bool isHandle(const NativeSlot &first) {
    constexpr uint32_t aboveAddresses = 48;
    return (first.u >> aboveAddresses) != 0;
}

void copyFirst(uint8_t (&out)[Record::mostBytes], const void *data, size_t size) {
    __builtin_memcpy(out, data, size < sizeof out ? size : sizeof out);
}

void add(SharedBlock &shared, Record &record) {
    TraceBox &box = shared.trace;
    record.frame = shared.api.gameFrames;
    const uint32_t written = box.written;
    box.records[written % TraceBox::recordCount] = record;
    __atomic_store_n(&box.written, written + 1, __ATOMIC_RELEASE);
}

} // namespace

void write(uintptr_t address, const void *data, size_t size, bool isRefused, const void *from) {
    SharedBlock *const shared = listenedTo();
    if (!shared) {
        return;
    }
    /* The hooks run on several threads of the game. Nearly all writes come from that of the scripts. */
    const Gate::Pass pass = gate.enter();
    if (!pass) {
        __atomic_fetch_add(&shared->trace.missed, 1, __ATOMIC_RELAXED);
        return;
    }
    const auto place = reinterpret_cast<uintptr_t>(from);
    const uint32_t times =
        timesToTell(*shared, place ^ mixed(address + size), hashOf(data, size) + (isRefused ? 1 : 0));
    if (times == 0) {
        return;
    }
    Record record = {.kind = isRefused ? TraceBox::Kind::Refused : TraceBox::Kind::Write,
                     .address = address,
                     .from = place,
                     .size = static_cast<uint32_t>(size),
                     .times = times};
    if (!isRefused) {
        copyFirst(record.before, reinterpret_cast<const void *>(address), size);
    }
    copyFirst(record.after, data, size);
    add(*shared, record);
}

void native(uintptr_t handler, const NativeSlot *arguments, int32_t count, const NativeSlot *result) {
    SharedBlock *const shared = listenedTo();
    if (!shared) {
        return;
    }
    const Gate::Pass pass = gate.enter();
    if (!pass) {
        __atomic_fetch_add(&shared->trace.missed, 1, __ATOMIC_RELAXED);
        return;
    }
    /* The arguments of most calls are new in each frame, such as a position. So a place counts whatever it passes,
     * and each record shows the call of that moment. Only whom it is about counts: the same place asks about the
     * player in every frame, and about somebody else once in a while, which is what one looks for. */
    const auto place = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    const uint64_t who = count >= 2 && isHandle(arguments[0]) ? arguments[1].u + 1 : 0;
    const uint32_t times = timesToTell(*shared, place ^ mixed(handler) ^ mixed(who), 0);
    if (times == 0) {
        return;
    }
    Record record = {.kind = TraceBox::Kind::Native,
                     .address = handler,
                     .from = place,
                     .size = static_cast<uint32_t>(count < 0 ? -count : count),
                     .times = times};
    constexpr size_t shown = 2;
    copyFirst(record.before, arguments, (record.size < shown ? record.size : shown) * sizeof(NativeSlot));
    copyFirst(record.after, result, shown * sizeof(NativeSlot));
    add(*shared, record);
}

} // namespace ol::trace

#endif
