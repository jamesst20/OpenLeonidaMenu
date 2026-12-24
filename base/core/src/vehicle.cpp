#include "ol/vehicle.hpp"

#include "core/objects.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr int32_t mostSeats = 16;
constexpr int32_t bodyParts = 8;
constexpr uint32_t nobody = 0x1ffff;

/* Something the game keeps about a vehicle, or 0. */
uintptr_t dataOf(const Vehicle &vehicle, AddressId source) {
    auto *const data = source.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = vehicle.object();
    return data && object ? data(numberOf(object)) : 0;
}

} // namespace

int32_t Vehicle::seatCount() const {
    const uintptr_t data = dataOf(*this, addresses::vehicleData);
    if (!data) {
        return 0;
    }
    const uintptr_t place = data + values::vehicleLayout.get();
    const uintptr_t changed = memory::readPointer(place + 8);
    const uintptr_t layout = changed ? changed : memory::readPointer(place);
    const int32_t count = layout ? memory::read<uint8_t>(layout + values::layoutSeats.get()) : 0;
    return count <= mostSeats ? count : 0;
}

int32_t Vehicle::insideSeatCount() const {
    constexpr bool takenToo = true;
    if (!natives::vehicleInsideSeats.isKnown()) {
        return seatCount();
    }
    return clamp(natives::vehicleInsideSeats.call<int32_t>(handle(), takenToo), 0, seatCount());
}

bool Vehicle::isSeatFree(int32_t seat) const {
    const uintptr_t riders = dataOf(*this, addresses::vehicleRiders);
    const auto slot = static_cast<uintptr_t>(seat - seats::driver) * sizeof(uint32_t);
    return riders && (memory::read<uint32_t>(riders + values::vehicleSeats.get() + slot) & nobody) == nobody;
}

void Vehicle::repair() const {
    setInvincible(false);
    natives::vehicleSetBodyHealth.call(handle(), 1.0F);
    natives::vehicleSetTankHealth.call(handle(), 1.0F);
    for (int32_t part = 0; part < bodyParts; part++) {
        natives::vehicleFixPart.call(handle(), part);
    }
    natives::vehicleFixAll.call(handle());
    repairEngine();
}

void Vehicle::repairEngine() const {
    natives::vehicleSetEngineHealth.call(handle(), 1.0F);
    natives::vehicleSetSmoking.call(handle(), false);
    natives::vehicleStartEngine.call(handle(), true, true, 0);
}

void Vehicle::explode() const {
    natives::vehicleExplode.call(handle(), true, 0, 0, 0);
}

void Vehicle::startEngine() const {
    natives::vehicleKeepEngine.call(handle(), true);
    natives::vehicleStartEngine.call(handle(), true, true, 0);
}

void Vehicle::letEngineStop() const {
    natives::vehicleKeepEngine.call(handle(), false);
}

void Vehicle::setFuel(float amount) const {
    natives::vehicleSetFuel.call(handle(), amount);
}

void Vehicle::wash() const {
    natives::vehicleWash.call(handle());
}

void Vehicle::putOnGround() const {
    natives::vehicleOnGround.call(handle(), true, 0, 0);
}

} // namespace ol
