#pragma once

#include "ol/ol.hpp"

/* What the game keeps about one of its objects, for an address that is a function from an entity's id to one kind of
 * data. 0 when it has none. */
inline uintptr_t dataOf(uintptr_t object, ol::AddressId source) {
    auto *const data = source.function<uintptr_t(uint32_t number)>();
    return data && object ? data(ol::memory::read<uint32_t>(object + ol::values::entityId.get())) : 0;
}

inline uintptr_t dataOf(const ol::Entity &entity, ol::AddressId source) {
    return dataOf(entity.object(), source);
}

/* Whether somebody holds or wears it, or it hangs on something else. */
inline bool isAttached(uintptr_t object) {
    constexpr uintptr_t isAttachedField = 0x14c;
    const uintptr_t attachment = dataOf(object, menu::addresses::entityAttachment);
    return attachment != 0 && ol::memory::read<uint8_t>(attachment + isAttachedField) != 0;
}
