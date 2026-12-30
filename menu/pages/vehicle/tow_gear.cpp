#include "vehicle/tow_gear.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

constexpr uintptr_t flagsPlace = 0x121;
constexpr uint8_t hasHitch = 1U << 0U;
constexpr uint8_t hasHook = 1U << 2U;
constexpr uintptr_t hitchPlace = 0x88;
constexpr uintptr_t hookPlace = 0xd8;

constexpr uintptr_t trailerPlace = 0x108; /* in the hitch */

/* In the hook, which may have several ropes. */
constexpr uintptr_t ropeCountPlace = 0x1c4;
constexpr uintptr_t ropesPlace = 0x1c8;
constexpr uintptr_t ropeSize = 0x280;
constexpr uintptr_t loadPlace = 0xd8; /* in a rope */

} // namespace

TowGear TowGear::of(const Entity &vehicle) {
    const uintptr_t gear = dataOf(vehicle, menu::addresses::vehicleTowing);
    if (!gear) {
        return {};
    }
    const auto flags = memory::read<uint8_t>(gear + flagsPlace);
    return {
        .hitch = (flags & hasHitch) != 0 ? memory::readPointer(gear + hitchPlace) : 0,
        .hook = (flags & hasHook) != 0 ? memory::readPointer(gear + hookPlace) : 0,
    };
}

bool TowGear::pulls(uintptr_t object) const {
    constexpr uint32_t mostRopes = 8;
    if (!object) {
        return false;
    }
    if (hitch && memory::readPointer(hitch + trailerPlace) == object) {
        return true;
    }
    const uint32_t ropes = hook ? memory::read<uint32_t>(hook + ropeCountPlace) : 0;
    const uintptr_t first = hook ? memory::readPointer(hook + ropesPlace) : 0;
    for (uint32_t i = 0; first && i < ropes && i < mostRopes; i++) {
        if (memory::readPointer(first + (i * ropeSize) + loadPlace) == object) {
            return true;
        }
    }
    return false;
}
