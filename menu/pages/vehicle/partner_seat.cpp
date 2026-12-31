#include "vehicle/partner_seat.hpp"

using namespace ol;

namespace {

Person seated; /* who was put in a seat and stays in it */

Person partnerNow() {
    return menu::natives::partnerPed.call<Person>();
}

/* Somebody at the wheel of another vehicle has their own way to go. */
bool drivesAnother(const Person &partner, const Vehicle &ofPlayer) {
    const Vehicle vehicle = partner.vehicle();
    return vehicle && vehicle != ofPlayer && menu::natives::pedSeat.call<int32_t>(partner) == seats::driver;
}

} // namespace

namespace partnerSeat {

bool isOn;

Person whoComesAlong() {
    constexpr float reach = 35.0F; /* metres */
    if (!isOn || !areKnown(needs<needed>)) {
        return {};
    }
    const Player player = Player::current();
    const Person partner = partnerNow();
    if (!partner || partner == player || !partner.isAlive() || drivesAnother(partner, player.vehicle())) {
        return {};
    }
    const bool isNear = partner.position().distanceSquared(player.position()) < reach * reach;
    return isNear ? partner : Person();
}

void seat(const Person &partner, const Vehicle &vehicle) {
    if (!partner) {
        return;
    }
    const int32_t end = vehicle.insideSeatCount() + seats::driver;
    for (int32_t i = seats::passenger; i < end; i++) {
        if (vehicle.isSeatFree(i)) {
            partner.enter(vehicle, i);
            seated = partner;
            return;
        }
    }
    showProblem("There is no seat for your partner.");
}

bool isIn(const Vehicle &vehicle) {
    if (!vehicle || !areKnown(needs<menu::natives::partnerPed, natives::pedVehicle>)) {
        return false;
    }
    const Person partner = partnerNow();
    return partner && partner.vehicle() == vehicle;
}

void forget() {
    seated = {};
}

void release() {
    if (seated) {
        seated.setStaysInSeat(false);
    }
    seated = {};
}

/* Else they could not take the wheel later, which the player would notice after a change to them. */
void update() {
    if (seated.handle() && (!seated.vehicle() || seated == Player::current())) {
        release();
    }
}

} // namespace partnerSeat
