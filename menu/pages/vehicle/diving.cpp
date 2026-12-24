#include "vehicle/diving.hpp"

#include "common/water.hpp"

using namespace ol;

namespace {

/* Why a vehicle does not drive. */
enum class Stopped : uint32_t {
    BrokenEngine = 2,
    UnderWater = 5,
};

void letDrive(const Vehicle &vehicle, Stopped reason) {
    auto *const setStopped = menu::addresses::vehicleSetStopped.function<void(uintptr_t, Stopped, bool)>();
    if (const uintptr_t riders = dataOf(vehicle, addresses::vehicleRiders); riders != 0 && setStopped) {
        setStopped(riders, reason, false);
    }
}

void mendEngines(const Vehicle &vehicle) {
    constexpr uint32_t most = 8;
    constexpr uintptr_t size = 0x120;
    const uintptr_t damage = dataOf(vehicle, menu::addresses::vehicleSeal);
    if (damage == 0) {
        return;
    }
    const uintptr_t engines = damage + menu::values::vehicleEngines.get();
    const auto count = memory::read<uint32_t>(engines);
    const uintptr_t first = memory::readPointer(engines + sizeof count);
    for (uint32_t i = 0; first != 0 && i < count && i < most; i++) {
        const uintptr_t broken = first + (i * size) + menu::values::engineBroken.get();
        if (memory::read<uint8_t>(broken) != 0) {
            memory::write<uint8_t>(broken, 0);
            letDrive(vehicle, Stopped::BrokenEngine);
        }
    }
}

/* Returns false while it is not under water. */
bool dive(const Vehicle &vehicle) {
    constexpr float drowns = 0.5F;
    const uintptr_t place = waterOf(vehicle);
    const auto water = memory::read<Water>(place);
    if (place == 0 || water.depth <= drowns) {
        return false;
    }
    setWaterFlag(place, Water::isFloating, false);
    mendEngines(vehicle);
    letDrive(vehicle, Stopped::UnderWater);
    vehicle.repairEngine();
    return true;
}

} // namespace

void Diving::update(const Player &player, const Vehicle &vehicle) {
    constexpr float extended = 100000.0F; /* seconds */
    constexpr float normal = -1.0F;
    const bool needsAir = vehicle && dive(vehicle);
    if (needsAir != hasAir_) {
        menu::natives::pedMaxBreath.call(player, needsAir ? extended : normal);
        hasAir_ = needsAir;
    }
}
