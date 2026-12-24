#include "vehicle/personal.hpp"

using namespace ol;

namespace {

Vehicle vehicle;
int32_t mark; /* on the map, or 0 */

void removeMark() {
    if (mark != 0) {
        menu::natives::markRemove.call(&mark);
        mark = 0;
    }
}

void frame() {
    if (mark != 0 && !vehicle) {
        personal::forget(); /* it is gone */
    }
}

} // namespace

namespace personal {

void choose() {
    constexpr uint32_t style = 0xd5287ecc; /* also the key of its name */
    const Vehicle chosen = Player::current().lastVehicle();
    if (!chosen) {
        showHelp("Get in a vehicle first.");
        return;
    }
    removeMark();
    vehicle = chosen;
    natives::entityKeep.call(vehicle, true, 0);
    mark = menu::natives::markAddFor.call<int32_t>(style, vehicle, style, 0, Handle{}, 0);
    if (mark != 0) {
        menu::natives::markName.call(mark, style);
    }
    showHelp("This is your personal vehicle now.");
}

void bring() {
    constexpr float distance = 5.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    if (!vehicle) {
        showHelp("You have no personal vehicle.");
        return;
    }
    if (player.vehicle() == vehicle) {
        return;
    }
    vehicle.setPosition(alongGround(player.position(), player.forward().horizontal() * distance) + above);
    vehicle.putOnGround();
}

void forget() {
    removeMark();
    vehicle = {};
}

} // namespace personal

const Feature personalFeature = {.frame = frame};
