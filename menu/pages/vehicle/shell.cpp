#include "vehicle/shell.hpp"
#include "vehicle/control_abi.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

/* People are hidden with the vehicle they sit in, and would still be when they get out. */
void showRiders(const Vehicle &vehicle) {
    using menu::abi::Who;
    constexpr uint32_t slotPart = 0x1ffff;
    auto *const show = menu::addresses::entityShow.function<void(uintptr_t object, Who who, bool on, bool attached)>();
    const uintptr_t riders = dataOf(vehicle, addresses::vehicleRiders);
    if (!show || !riders) {
        return;
    }
    const EntityList people(EntityKind::Person);
    const uintptr_t seats = riders + values::vehicleSeats.get();
    for (int32_t i = 0; i < vehicle.seatCount(); i++) {
        const auto rider = memory::read<uint32_t>(seats + (static_cast<uintptr_t>(i) * sizeof(uint32_t)));
        const uint32_t slot = rider & slotPart; /* all ones for nobody */
        if (const uintptr_t person = slot < people.size() ? people.at(slot) : 0) {
            show(person, Who::Script, true, true);
        }
    }
}

} // namespace

void Shell::put(const Entity &object, const Vehicle &vehicle, const Place &place) {
    object_ = object;
    vehicle_ = vehicle;
    attach(place);
    vehicle_.setVisible(false);
    object_.setVisible(true); /* it was hidden with the vehicle */
    showRiders(vehicle_);
}

void Shell::move(const Place &place) const {
    menu::natives::entityDetach.call(object_, true, true);
    attach(place);
}

void Shell::takeOff() {
    object_.remove();
    if (vehicle_) {
        vehicle_.setVisible(true);
    }
    forget();
}

void Shell::forget() {
    object_ = {};
    vehicle_ = {};
}

void Shell::attach(const Place &place) const {
    constexpr int32_t noPart = -1;
    constexpr int32_t usualOrder = 2;
    menu::natives::entityHold.call(object_, false);
    menu::natives::entityAttach.call(object_, vehicle_, noPart, place.offset, place.turn, false, false, false, false,
                                     usualOrder);
    menu::natives::entityCollision.call(object_, false, 0, 1);
}
