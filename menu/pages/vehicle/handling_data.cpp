#include "vehicle/handling_data.hpp"

using namespace ol;

uintptr_t handlingSection(uintptr_t vehicle, AddressId kind) {
    constexpr uint32_t mostSections = 64;
    auto *const handlingOf = menu::addresses::vehicleHandling.function<uintptr_t(uint32_t number)>();
    const uintptr_t data =
        vehicle && handlingOf ? handlingOf(memory::read<uint32_t>(vehicle + ol::values::entityId.get())) : 0;
    if (!data) {
        return 0;
    }
    const auto count = memory::read<uint32_t>(data + 0x24);
    const uintptr_t sections = memory::readPointer(data + 0x28);
    for (uint32_t i = 0; sections && i < count && count <= mostSections; i++) {
        const uintptr_t section = memory::readPointer(sections + (i * sizeof(uintptr_t)));
        if (section && memory::readPointer(section) == kind.get()) {
            return section;
        }
    }
    return 0;
}

int32_t WheelHandling::axlesIn(uintptr_t section) {
    const int32_t axles = memory::readPointer(section + axleList) ? memory::read<uint16_t>(section + axleList + 8) : 0;
    return axles < mostAxles ? axles : mostAxles;
}

WheelHandling WheelHandling::of(uintptr_t section) {
    WheelHandling handling;
    if (!section) {
        return handling;
    }
    handling.shared_ = memory::read<Shared>(section + sharedPlace);
    handling.axleCount_ = axlesIn(section);
    const uintptr_t axles = memory::readPointer(section + axleList);
    for (int32_t i = 0; i < handling.axleCount_; i++) {
        handling.axles_[i] = memory::read<Axle>(axles + (static_cast<uintptr_t>(i) * axleSize) + axlePlace);
    }
    return handling;
}

void WheelHandling::writeTo(uintptr_t section) const {
    if (!section || axleCount_ <= 0) {
        return;
    }
    memory::write<Shared>(section + sharedPlace, shared_);
    const uintptr_t axles = memory::readPointer(section + axleList);
    for (int32_t i = 0; i < axlesIn(section); i++) {
        /* Some vehicles have the same numbers for all axles, and only one of them. */
        const Axle &axle = axles_[i < axleCount_ ? i : axleCount_ - 1];
        memory::write<Axle>(axles + (static_cast<uintptr_t>(i) * axleSize) + axlePlace, axle);
    }
}

bool WheelHandling::isIn(uintptr_t section) const {
    const auto now = memory::read<Shared>(section + sharedPlace);
    return sameBytes(now.unchanged, shared_.unchanged, sizeof shared_.unchanged);
}
