#include "animations/clip_file.hpp"

using namespace ol;

namespace {

/* All animation files that the game has. Those that are loaded have an address in the pool. */
struct Store {
    uintptr_t pool;
    uint32_t stride;
    uint32_t count;
    uint8_t unknown1[0x30];
    uintptr_t files;
    uint8_t unknown2[0x8];
    uintptr_t buckets;
    uint32_t bucketCount;
};

static_assert(offsetof(Store, files) == 0x40, "the store must match the game");
static_assert(offsetof(Store, bucketCount) == 0x58, "the store must match the game");

struct File {
    uint32_t name;
    uint32_t slot;
    uint32_t next;
};

/* The clips in a file, in lists by the remainder of their name. */
struct Clips {
    uint8_t unknown[0x48];
    uintptr_t buckets;
    uint16_t bucketCount;
};

static_assert(offsetof(Clips, bucketCount) == 0x50, "animation files must match the game");

struct Node {
    uint32_t name;
    uint8_t unknown[0xc];
    uintptr_t next;
};

static_assert(offsetof(Node, next) == 0x10, "animation files must match the game");

/* More steps than any list has, in case the game changes one meanwhile. */
constexpr int32_t mostSteps = 256;

/* The address of a loaded file, or 0. */
uintptr_t clipsOf(uint32_t name) {
    constexpr uint32_t slotBits = 0x3fffff;
    constexpr uint32_t none = 0xffffffff;
    const auto store = memory::read<Store>(menu::addresses::animationFiles.get());
    if (store.bucketCount == 0) {
        return 0;
    }
    auto index = memory::read<uint32_t>(store.buckets + ((name % store.bucketCount) * sizeof(uint32_t)));
    for (int32_t i = 0; i < mostSteps && index != none; i++) {
        const auto file = memory::read<File>(store.files + (index * sizeof(File)));
        if (file.name == name) {
            const uintptr_t slot = file.slot & slotBits;
            return slot < store.count ? memory::readPointer(store.pool + (slot * store.stride)) : 0;
        }
        index = file.next;
    }
    return 0;
}

} // namespace

uint32_t clipIn(uint32_t file) {
    constexpr uint32_t usual = 0x44e21c90;
    const uintptr_t address = clipsOf(file);
    if (address == 0) {
        return 0;
    }
    const auto clips = memory::read<Clips>(address);
    uint32_t first = 0;
    for (uint32_t i = 0; i < clips.bucketCount; i++) {
        uintptr_t next = memory::readPointer(clips.buckets + (i * sizeof(uintptr_t)));
        for (int32_t step = 0; step < mostSteps && next != 0; step++) {
            const auto node = memory::read<Node>(next);
            if (node.name == usual) {
                return usual;
            }
            first = first != 0 ? first : node.name;
            next = memory::readPointer(next + offsetof(Node, next));
        }
    }
    return first;
}
