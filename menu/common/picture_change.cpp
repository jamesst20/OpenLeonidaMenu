#include "common/picture_change.hpp"

using namespace ol;

const PictureChange *findPictureChange(uint32_t name) {
    struct Entry {
        uint32_t name;
        uint32_t padding;
        const PictureChange *change;
    };
    const uintptr_t table = menu::addresses::pictureChanges.get();
    const auto *const entries = reinterpret_cast<const Entry *>(memory::readPointer(table));
    int32_t low = 0;
    int32_t high = entries ? memory::read<uint16_t>(table + sizeof(uintptr_t)) : 0;
    while (low < high) {
        const int32_t middle = (low + high) / 2;
        if (entries[middle].name == name) {
            return entries[middle].change;
        }
        if (entries[middle].name < name) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return nullptr;
}

/* Returns its bit among those that are shown. The game does not add one twice. */
uint64_t ShownChange::show() const {
    using Add = uint64_t(uint32_t name, bool again, float strength);
    auto *const add = menu::addresses::pictureChangeAdd.function<Add>();
    return add ? add(name_, true, 1.0F) : 0;
}

void ShownChange::update(bool on) {
    if (on) {
        show();
    } else if (isShown_) {
        const uint64_t place = show(); /* it tells which one it is */
        const uintptr_t shown = menu::addresses::pictureChangesShown.get();
        memory::write<uint64_t>(shown, memory::read<uint64_t>(shown) & ~place);
    }
    isShown_ = on;
}
