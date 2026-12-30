#include "vehicle/handling_data.hpp"

using namespace ol;

HandlingSections HandlingSections::of(uintptr_t vehicle) {
    auto *const handlingOf = menu::addresses::vehicleHandling.function<uintptr_t(uint32_t number)>();
    const uintptr_t data =
        vehicle && handlingOf ? handlingOf(memory::read<uint32_t>(vehicle + ol::values::entityId.get())) : 0;
    return data ? HandlingSections(memory::readPointer(data + 0x28), memory::read<uint32_t>(data + 0x24))
                : HandlingSections(0, 0);
}

HandlingSections HandlingSections::of(VehicleModel model) {
    const uintptr_t info = areKnown(needs<modelHandlingNeeds>) ? modelInfo(static_cast<uint64_t>(model)) : 0;
    if (!info) {
        return {0, 0};
    }
    const uintptr_t list = menu::addresses::handlingList.get();
    const int32_t place = memory::read<int16_t>(info + menu::values::modelHandling.get());
    const int32_t count = memory::read<uint16_t>(list + sizeof(uintptr_t));
    if (place <= 0 || place >= count) {
        return {0, 0};
    }
    const uintptr_t handling =
        memory::readPointer(memory::readPointer(list) + (static_cast<uintptr_t>(place) * sizeof(uintptr_t)));
    return handling ? HandlingSections(memory::readPointer(handling + 0x18), memory::read<uint32_t>(handling + 0x14))
                    : HandlingSections(0, 0);
}

uintptr_t HandlingSections::find(AddressId kind) const {
    constexpr uint32_t mostSections = 64;
    for (uint32_t i = 0; sections_ && i < count_ && count_ <= mostSections; i++) {
        const uintptr_t section = memory::readPointer(sections_ + (i * sizeof(uintptr_t)));
        if (section && memory::readPointer(section) == kind.get()) {
            return section;
        }
    }
    return 0;
}

int32_t WheelHandling::axlesIn(uintptr_t section) {
    const int32_t axles =
        memory::readPointer(section + HandlingAxles::list) ? memory::read<uint16_t>(section + HandlingAxles::count) : 0;
    return axles < mostAxles ? axles : mostAxles;
}

WheelHandling WheelHandling::of(uintptr_t section) {
    WheelHandling handling;
    if (!section) {
        return handling;
    }
    handling.shared_ = memory::read<Shared>(section + sharedPlace);
    handling.axleCount_ = axlesIn(section);
    const uintptr_t axles = memory::readPointer(section + HandlingAxles::list);
    for (int32_t i = 0; i < handling.axleCount_; i++) {
        handling.axles_[i] = memory::read<Axle>(axles + (static_cast<uintptr_t>(i) * HandlingAxles::size) + axlePlace);
    }
    return handling;
}

void WheelHandling::writeTo(uintptr_t section) const {
    if (!section || axleCount_ <= 0) {
        return;
    }
    memory::write<Shared>(section + sharedPlace, shared_);
    const uintptr_t axles = memory::readPointer(section + HandlingAxles::list);
    for (int32_t i = 0; i < axlesIn(section); i++) {
        /* Some vehicles have the same numbers for all axles, and only one of them. */
        const Axle &axle = axles_[i < axleCount_ ? i : axleCount_ - 1];
        memory::write<Axle>(axles + (static_cast<uintptr_t>(i) * HandlingAxles::size) + axlePlace, axle);
    }
}

bool WheelHandling::isIn(uintptr_t section) const {
    const auto now = memory::read<Shared>(section + sharedPlace);
    return sameBytes(now.unchanged, shared_.unchanged, sizeof shared_.unchanged);
}
