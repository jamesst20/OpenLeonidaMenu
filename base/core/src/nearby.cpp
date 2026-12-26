#include "ol/nearby.hpp"

#include "core/objects.hpp"
#include "ol/memory.hpp"
#include "ol/player.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr uint32_t mostSlots = 32768;
constexpr uint32_t slotUsed = 0x1ffff;
constexpr float cellSize = 32.0F; /* metres: positions are stored as a cell and a place in it */

template <typename Visit> void visitNear(EntityKind kind, float radius, const Visit &visit) {
    const Player player = Player::current();
    const uintptr_t own = kind == EntityKind::Vehicle ? player.vehicle().object() : player.object();
    const Vec3 center = player.position();
    for (const uintptr_t object : EntityList(kind)) {
        if (object == own || objectPosition(object).distanceSquared(center) > radius * radius) {
            continue;
        }
        if (kind != EntityKind::Object || !isRemoved(object)) {
            visit(object);
        }
    }
}

} // namespace

EntityList::EntityList(EntityKind kind) {
    const uintptr_t lists = addresses::entityLists.get();
    const uintptr_t source =
        lists ? memory::readPointer(lists + (static_cast<uintptr_t>(kind) * sizeof(uintptr_t))) : 0;
    if (!source) {
        return;
    }
    items_ = memory::readPointer(source);
    stride_ = memory::read<uint32_t>(source + 0x8);
    flags_ = memory::readPointer(source + 0x20);
    const auto size = memory::read<uint32_t>(source + 0xc);
    size_ = items_ && flags_ && size <= mostSlots ? size : 0;
}

uintptr_t EntityList::at(uint32_t slot) const {
    const auto flags = memory::read<uint32_t>(flags_ + (static_cast<uintptr_t>(slot) * sizeof(uint32_t)));
    return (flags & slotUsed) == slotUsed ? items_ + (static_cast<uintptr_t>(slot) * stride_) : 0;
}

Vec3 objectPosition(uintptr_t object) {
    const uintptr_t cell = object + values::entityCell.get();
    Vec3 position = memory::read<Vec3>(object + values::entityPlace.get());
    position.x += cellSize * static_cast<float>(memory::read<int16_t>(cell));
    position.y += cellSize * static_cast<float>(memory::read<int16_t>(cell + 2));
    position.w = 0.0F;
    return position;
}

uint64_t modelOf(uintptr_t object) {
    const uintptr_t archetype = object ? memory::readPointer(object + values::entityArchetype.get()) : 0;
    return archetype ? memory::read<uint64_t>(archetype + values::archetypeModel.get()) : 0;
}

uint32_t originOf(uintptr_t object) {
    return object ? (memory::read<uint32_t>(object + values::entityOrigin.get()) >> 18U) & 0xfU : 0;
}

uint32_t numberOf(uintptr_t object) {
    return object ? memory::read<uint32_t>(object + values::entityId.get()) : 0;
}

bool isRemoved(uintptr_t object) {
    constexpr uint32_t presenceBits = 0x3;
    return (memory::read<uint8_t>(object + values::entityPresence.get()) & presenceBits) == 0;
}

bool isFromMission(uintptr_t object) {
    const uint32_t origin = originOf(object);
    return origin == 6 || origin == 7;
}

bool removeObject(uintptr_t object) {
    const Player player = Player::current();
    if (!object || object == player.object() || object == player.vehicle().object()) {
        return false;
    }
    const auto kind = static_cast<EntityKind>(memory::read<uint8_t>(object + values::entityKind.get()));
    const AddressId source = kind == EntityKind::Vehicle ? addresses::vehicleDelete : addresses::entityDelete;
    auto *const remove = source.function<void(uintptr_t object)>();
    if (!remove) {
        return false;
    }
    remove(object);
    return true;
}

void eachObjectNear(EntityKind kind, float radius, void (*visit)(uintptr_t object)) {
    visitNear(kind, radius, visit);
}

void eachNear(EntityKind kind, float radius, void (*visit)(const Entity &entity)) {
    visitNear(kind, radius, [visit](uintptr_t object) {
        if (const Entity entity = Entity::of(object); entity.handle()) {
            visit(entity);
        }
    });
}

} // namespace ol
