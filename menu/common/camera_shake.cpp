#include "common/camera_shake.hpp"

using namespace ol;

namespace {

/* The game's tables. */
struct Files {
    uint32_t unknown;
    uint32_t count;
    uintptr_t files; /* pointers to them */
};

struct File {
    uint8_t unknown[0x18];
    uintptr_t buckets; /* pointers to the first entry of each */
    uint32_t bucketCount;
};

struct Entry {
    uint32_t name;
    uintptr_t shake;
    uintptr_t next;
};

struct Frames {
    uint16_t count;
    uint16_t room; /* the same number, and nothing changes this one */
};

constexpr uintptr_t framesField = 0x30;

uintptr_t findIn(const File &file, uint32_t name) {
    constexpr int32_t mostEntries = 64; /* in one bucket */
    if (file.bucketCount == 0) {
        return 0;
    }
    uintptr_t at = memory::readPointer(file.buckets + (name % file.bucketCount * sizeof(uintptr_t)));
    for (int32_t i = 0; at != 0 && i < mostEntries; i++) {
        const auto entry = memory::read<Entry>(at);
        if (entry.name == name) {
            return memory::isReadable(entry.shake, framesField + sizeof(Frames)) ? entry.shake : 0;
        }
        at = memory::isReadable(entry.next, sizeof(Entry)) ? entry.next : 0;
    }
    return 0;
}

void mute(uintptr_t shake, bool muted) {
    const auto frames = memory::read<Frames>(shake + framesField);
    const uint16_t wanted = muted ? 0 : frames.room;
    if (frames.count != wanted) {
        memory::write<uint16_t>(shake + framesField, wanted);
    }
}

} // namespace

void muteShakes(List<const uint32_t> names, bool muted) {
    constexpr uint32_t mostFiles = 1000;
    const uintptr_t table = memory::readPointer(menu::addresses::cameraShakes.get());
    const auto files = memory::read<Files>(table);
    for (uint32_t i = 0; i < files.count && i < mostFiles; i++) {
        const uintptr_t place = memory::readPointer(files.files + (i * sizeof(uintptr_t)));
        const auto file = memory::read<File>(place);
        for (const uint32_t name : names) {
            if (const uintptr_t shake = findIn(file, name)) {
                mute(shake, muted);
            }
        }
    }
}
