#include "common/script_data.hpp"

#include "common/game_lock.hpp"
#include "common/game_table.hpp"

using namespace ol;

namespace {

constexpr uintptr_t classGroupsField = 0x10; /* in the headers of both tables about classes */

struct DataSlot {
    uint32_t key; /* the group is not chosen by the name itself, so it can only be searched */
    uintptr_t data;
    uintptr_t unknown;
};

struct ClassSlot {
    uint32_t key;
    uintptr_t fields;
};

struct FieldSlot {
    uint32_t key;
    uintptr_t unknown1;
    uint32_t offset;
    uint32_t unknown2;
    uint32_t type;
    uint32_t flags;
};

static_assert(sizeof(DataSlot) == 0x18 && sizeof(ClassSlot) == 0x10, "a slot must match the game");
static_assert(sizeof(FieldSlot) == 0x20 && offsetof(FieldSlot, type) == 0x18, "a field must match the game");

/* What the handle of an object leads to, or 0. */
uintptr_t objectOf(uint32_t handle) {
    constexpr uint32_t isUsed = 1U << 31U;
    constexpr uintptr_t kindsField = 0x15a8;
    constexpr uintptr_t kindSize = 0x40;
    constexpr uintptr_t strideField = 0xc;
    constexpr uintptr_t addressMask = 0x00ffffffffffffff;
    const uintptr_t objects = memory::readPointer(menu::addresses::scriptObjects.get());
    if (objects == 0 || (handle & isUsed) == 0) {
        return 0;
    }
    const uintptr_t kind = objects + kindsField + ((handle & 0xfU) * kindSize);
    const uintptr_t table = memory::readPointer(kind);
    const auto stride = memory::read<uint32_t>(kind + strideField);
    const uintptr_t place = (handle >> 4U) & 0xffffU;
    /* Not readPointer, because the highest byte is something else. */
    return table != 0 ? memory::read<uint64_t>(table + (place * stride)) & addressMask : 0;
}

} // namespace

ScriptData ScriptData::find(uint32_t name) {
    constexpr uintptr_t handleField = 0x4c0;
    constexpr uintptr_t classField = 0x4c8;
    constexpr uintptr_t objectHeader = 8;
    ScriptData found;
    const GameLock lock(addresses::inventoryLock.get());
    uintptr_t data = 0;
    GameTable<DataSlot>(menu::addresses::scriptData).forEach([&](const DataSlot &slot) {
        if (slot.key == name) {
            data = slot.data;
        }
    });
    if (data == 0) {
        return found;
    }
    const uintptr_t object = objectOf(memory::read<uint32_t>(data + handleField));
    const auto type = memory::read<uint32_t>(data + classField);
    const GameTable<ClassSlot> classes(menu::addresses::scriptClasses.get(), classGroupsField);
    found.fields_ = classes.find(type).fields;
    found.values_ = object != 0 && found.fields_ != 0 ? object + objectHeader : 0;
    return found;
}

bool ScriptData::isOn(uint32_t field) const {
    constexpr uint32_t boolType = 0x7edc69db;
    if (values_ == 0) {
        return false;
    }
    const FieldSlot slot = GameTable<FieldSlot>(fields_, classGroupsField).find(field);
    return slot.type == boolType && memory::read<uint8_t>(values_ + slot.offset) != 0;
}
