#include "common/map_mark.hpp"

using namespace ol;

void MapMark::show(const Vec3 &place) {
    constexpr uint32_t dotStyle = 0xac3a2a2b;
    if (mark_ == 0 || !menu::natives::mapMarkMove.call<bool>(mark_, place)) {
        mark_ = menu::natives::mapMarkAdd.call<uint32_t>(dotStyle, place);
    }
}

/* The native for this removes only the marks of the script it is called from, which is not always the same one. */
void MapMark::hide() {
    constexpr int32_t markKind = 16;
    using Lock = void(uintptr_t lock);
    if (mark_ == 0) {
        return;
    }
    auto *const enter = addresses::lockEnter.function<Lock>();
    auto *const leave = addresses::lockLeave.function<Lock>();
    auto *const remove = menu::addresses::mapMarkRemove.function<void(int32_t kind, uint32_t mark)>();
    if (enter && leave && remove) {
        const uintptr_t lock = addresses::inventoryLock.get();
        enter(lock);
        remove(markKind, mark_);
        leave(lock);
    }
    mark_ = 0;
}
