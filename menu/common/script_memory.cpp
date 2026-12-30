#include "common/script_memory.hpp"

using namespace ol;

namespace {

struct Descriptor {
    uintptr_t start;
    uint8_t unknown[0x30];
    uint64_t size;
};

static_assert(offsetof(Descriptor, size) == 0x38, "the memory of scripts must match the game");

constexpr uintptr_t classId = 0x10;

} // namespace

ScriptMemory ScriptMemory::find() {
    constexpr uint64_t most = 0x4000000;
    const auto found = memory::read<Descriptor>(menu::addresses::scriptMemory.get());
    if (found.start == 0 || found.size > most) {
        return {};
    }
    return {.start = found.start, .size = found.size};
}

bool ScriptMemory::canHave(uintptr_t object, uint64_t itsSize) const {
    return object >= start && itsSize <= size && object - start <= size - itsSize && object % alignof(uintptr_t) == 0;
}

uint64_t scriptClassOf(uintptr_t object) {
    const uintptr_t itsClass = memory::readPointer(object);
    return itsClass != 0 ? memory::read<uint64_t>(itsClass + classId) : 0;
}
