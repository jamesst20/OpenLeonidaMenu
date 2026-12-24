#pragma once

#include "ol/ol.hpp"

/* What the game keeps about an entity besides its object, for an address that is a function from an entity's id to one
 * kind of data. 0 when it has none. */
inline uintptr_t dataOf(const ol::Entity &entity, ol::AddressId source) {
    auto *const data = source.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = entity.object();
    return data && object ? data(ol::memory::read<uint32_t>(object + ol::values::entityId.get())) : 0;
}
