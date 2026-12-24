#include "ol/entity.hpp"

#include "core/objects.hpp"
#include "ol/game.hpp"
#include "ol/memory.hpp"
#include "ol/player.hpp"
#include "ol/ray.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr uint32_t applyFrames = 15;
constexpr uint32_t spareHandles = 512; /* left for the game itself */

constexpr float rayAbove = 0.3F;  /* so that it does not hit the ground */
constexpr float rayBeyond = 0.8F; /* the room that the body needs */

bool hasRoom(AddressId tableAddress) {
    const uintptr_t table = memory::readPointer(tableAddress.get());
    return table && memory::read<uint32_t>(table + 0x10) + spareHandles < memory::read<uint32_t>(table + 0xc);
}

bool canMakeHandle() {
    return hasRoom(addresses::handles) && hasRoom(addresses::handleLinks);
}

Vec3 axis(const Entity &entity, ValueId place, const Vec3 &fallback) {
    const uintptr_t object = entity.object();
    if (!object) {
        return fallback;
    }
    Vec3 direction = memory::read<Vec3>(object + place.get());
    direction.w = 0.0F;
    return direction;
}

/* Who made it. */
uint32_t originOf(const Entity &entity) {
    const uintptr_t object = entity.object();
    return object ? (memory::read<uint32_t>(object + values::entityOrigin.get()) >> 18U) & 0xfU : 0;
}

} // namespace

uintptr_t Entity::object() const {
    auto *const find = addresses::entityObject.function<uintptr_t(const Handle *handle)>();
    return find && handle_ ? find(&handle_) : 0;
}

Entity Entity::of(uintptr_t object) {
    enum Mode : int32_t { Find = 0, Make = 2 };
    auto *const find = addresses::entityHandle.function<void(uintptr_t object, Handle *out, Mode mode)>();
    Handle handle;
    if (find && object) {
        find(object, &handle, Find);
        if (handle == Handle{} && canMakeHandle()) {
            find(object, &handle, Make);
        }
    }
    return Entity(handle);
}

EntityKind Entity::kind() const {
    const uintptr_t object = this->object();
    return object ? static_cast<EntityKind>(memory::read<uint8_t>(object + values::entityKind.get()))
                  : EntityKind::None;
}

uint64_t Entity::model() const {
    return modelOf(object());
}

Person Entity::asPerson() const {
    return kind() == EntityKind::Person ? Person(handle_) : Person();
}

Vehicle Entity::asVehicle() const {
    return kind() == EntityKind::Vehicle ? Vehicle(handle_) : Vehicle();
}

Vec3 Entity::position() const {
    return natives::entityPosition.call<Vec3>(handle_, true);
}

float Entity::height() const {
    return natives::entityHeight.call<float>(handle_, 0);
}

Vec3 Entity::forward() const {
    return axis(*this, values::entityForward, {.x = 0.0F, .y = 1.0F, .z = 0.0F});
}

Vec3 Entity::right() const {
    return axis(*this, values::entityRight, {.x = 1.0F, .y = 0.0F, .z = 0.0F});
}

void Entity::setPosition(const Vec3 &position) const {
    natives::entityMove.call(handle_, position, 1, 0, 0, 0);
}

bool Entity::canMoveBy(const Vec3 &step) const {
    const float length = step.length();
    if (length <= 0.0F) {
        return true;
    }
    const Vec3 start = position() + Vec3{.z = rayAbove};
    const Vec3 end = start + (step * (1.0F + (rayBeyond / length)));
    RayEnd found;
    return castRay(start, end, RayKind::Solid, *this, found) && !found.hit;
}

bool Entity::moveBy(const Vec3 &step) const {
    if (!canMoveBy(step)) {
        return false;
    }
    if (step.length() > 0.0F) {
        setPosition(position() + step);
    }
    return true;
}

Vec3 Entity::velocity() const {
    return natives::entityVelocity.call<Vec3>(handle_, 0);
}

void Entity::setVelocity(const Vec3 &velocity) const {
    natives::entitySetVelocity.call(handle_, velocity);
}

void Entity::setSpin(float pitch, float roll, float yaw) const {
    Vec3 spin = (right() * pitch) + (forward() * roll);
    spin.z += yaw;
    natives::entitySpin.call(handle_, spin);
}

int32_t Entity::health() const {
    return natives::entityHealth.call<int32_t>(handle_);
}

/* Some kinds of damage hurt a person who is invincible, so each of them gets a scale too. */
void Entity::setInvincible(bool on) const {
    constexpr uint8_t damageKinds[] = {1, 2, 4, 7, 8, 10, 11, 12, 17};
    natives::entityInvincible.call(handle_, on);
    if (kind() != EntityKind::Person) {
        return;
    }
    natives::pedKeepSeat.call(handle_, on);
    for (const uint8_t damage : damageKinds) {
        natives::pedDamageScale.call(handle_, damage, on ? 0.0F : 1.0F);
    }
}

void Entity::setFrozen(bool on) const {
    natives::entityFreeze.call(handle_, on);
}

void Entity::setVisible(bool on) const {
    natives::entityVisible.call(handle_, on);
}

bool Entity::isStreetLife() const {
    const uint32_t origin = originOf(*this);
    return origin >= 1 && origin <= 5;
}

bool Entity::isFromMission() const {
    const uint32_t origin = originOf(*this);
    return origin == 6 || origin == 7;
}

bool Entity::remove() const {
    const uintptr_t object = this->object();
    const Player player = Player::current();
    if (!object || object == player.object() || object == player.vehicle().object()) {
        return false;
    }
    const AddressId source = kind() == EntityKind::Vehicle ? addresses::vehicleDelete : addresses::entityDelete;
    auto *const removeObject = source.function<void(uintptr_t object)>();
    if (!removeObject) {
        return false;
    }
    removeObject(object);
    return true;
}

void EntitySwitch::update(const Entity &entity) {
    const Entity wanted = on_ ? entity : Entity();
    if (entity_.handle() && entity_ != wanted) {
        apply_(entity_, false);
        entity_ = {};
    }
    if (wanted.handle() && (!entity_.handle() || frameNumber() - applied_ >= applyFrames)) {
        apply_(wanted, true);
        entity_ = wanted;
        applied_ = frameNumber();
    }
}

} // namespace ol
