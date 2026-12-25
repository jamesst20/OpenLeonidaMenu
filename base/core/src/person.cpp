#include "ol/person.hpp"

#include "core/host.hpp"
#include "ol/memory.hpp"
#include "ol/player.hpp"
#include "ol/scheduler.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr int32_t armourPlates = 6;
constexpr uint32_t human = 0xf6a70676;
constexpr uint32_t outInWorld = 0x4;
constexpr uint32_t groupOfPlayer = 0x6f0783f5;

} // namespace

bool Person::isAnimal() const {
    const uintptr_t object = this->object();
    const uintptr_t archetype = object ? memory::readPointer(object + values::entityArchetype.get()) : 0;
    return archetype && memory::read<uint32_t>(archetype + values::archetypeSpecies.get()) != human;
}

bool Person::isOut() const {
    const uintptr_t object = this->object();
    return object && (memory::read<uint32_t>(object + values::entityOrigin.get()) & outInWorld) != 0;
}

int32_t Person::maxHealth() const {
    return natives::pedMaxHealth.call<int32_t>(handle());
}

void Person::setHealth(int32_t points) const {
    if (points > 0) {
        natives::entitySetHealth.call(handle(), points, 0, 0, 0, 0);
    } else {
        kill();
    }
}

bool Person::refillArmour() const {
    bool hasArmour = false;
    for (int32_t plate = 0; plate < armourPlates; plate++) {
        const auto most = natives::pedMaxArmour.call<float>(handle(), plate);
        if (most > 0.0F) {
            natives::pedSetArmour.call(handle(), most, plate);
            hasArmour = true;
        }
    }
    return hasArmour;
}

void Person::kill() const {
    /* The game crashes when someone dies who is not out yet. */
    if (isAlive() && isOut()) {
        setInvincible(false);
        natives::entitySetHealth.call(handle(), 0, 0, 0, 0, 0);
    }
}

void Person::revive() const {
    if (!*this || isAlive()) {
        return;
    }
    natives::pedResurrect.call(handle());
    heal();
    stop();
}

void Person::wear(const Outfit &outfit) const {
    natives::pedWear.call(handle(), outfit.id, outfit.variant, 0);
}

Vehicle Person::vehicle() const {
    return natives::pedVehicle.call<Vehicle>(handle(), false);
}

void Person::enter(const Vehicle &vehicle, int32_t seat) const {
    setStaysInSeat(seat != seats::driver);
    /* Outside a script, a player who is seated while on foot cannot walk after getting out. It works when what they do
     * has ended before. */
    if (host()->ticksOutsideScripts && *this == Player::current() && !this->vehicle()) {
        constexpr Wait untilStopped = {.frames = 2};
        stop();
        if (Scheduler::later(untilStopped,
                             [vehicle, seat] { natives::pedIntoVehicle.call(Player::current(), vehicle, seat); })) {
            return;
        }
    }
    natives::pedIntoVehicle.call(handle(), vehicle, seat);
}

void Person::setStaysInSeat(bool on) const {
    constexpr int32_t staysInSeat = 0x33;
    natives::pedSetFlag.call(handle(), staysInSeat, on);
}

void Person::walkTo(const Vec3 &place, Pace pace) const {
    natives::pedWalkTo.call(handle(), place, static_cast<float>(pace), 0);
}

void Person::attack(const Person &target) const {
    constexpr int32_t flags = 16;
    natives::pedAttack.call(handle(), target, 0, flags, -1, 0);
}

void Person::stop() const {
    natives::pedStopTasks.call(handle(), 0, 0, 1, 1, 0);
}

void Person::followPlayer() const {
    const auto crew = natives::playerCrew.call<Handle>(Player::current());
    if (crew == Handle{}) { /* the number of a crew may be 0, unlike that of a person */
        return;
    }
    natives::pedSetGroup.call(handle(), groupOfPlayer, 0);
    natives::pedJoinCrew.call(handle(), crew);
    natives::pedNeverLeavesCrew.call(handle(), crew, 0);
}

void Person::stopFollowing() const {
    natives::pedLeaveCrew.call(handle());
    stop();
}

void Person::setAccuracy(int32_t percent) const {
    natives::pedAccuracy.call(handle(), percent);
}

} // namespace ol
