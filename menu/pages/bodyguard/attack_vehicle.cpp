#include "bodyguard/attack_vehicle.hpp"

#include "bodyguard/bodyguard.hpp"
#include "bodyguard/parked_car.hpp"

using namespace ol;

namespace {

AttackVehicle *waiting; /* for somebody or something to load */

/* A place in the air that the player could see, first behind them. */
Vec3 placeInTheAir() {
    constexpr float away = 70.0F; /* metres */
    constexpr float up = 45.0F;
    constexpr Vec3 above = {.z = 90.0F};
    const Player player = Player::current();
    const Vec3 forward = player.forward().horizontal();
    const Vec3 right = {.x = forward.y, .y = -forward.x};
    const Vec3 ways[] = {forward * -1.0F, right, right * -1.0F, forward};
    for (const Vec3 &way : ways) {
        const Vec3 step = (way * away) + Vec3{.z = up};
        if (player.canMoveBy(step)) {
            return player.position() + step;
        }
    }
    return player.position() + above;
}

} // namespace

void AttackVehicle::sendCar() {
    constexpr float nearest = 20.0F; /* metres */
    if (step_ != Step::None) {
        return;
    }
    vehicle_ = findParkedCar(nearest);
    if (!vehicle_) {
        showProblem("There is no parked vehicle nearby.");
        return;
    }
    step_ = Step::Boarding;
    seat_ = seats::driver;
    lastSeat_ = seats::passenger;
}

void AttackVehicle::sendHelicopter() {
    if (step_ != Step::None) {
        return;
    }
    const Vec3 place = placeInTheAir();
    const VehicleRequest request = {
        .model = VehicleModel::Maverick,
        .position = place,
        .forward = (Player::current().position() - place).horizontal(),
        .inTheAir = true,
    };
    const bool isAccepted = requestVehicle(
        request, [](const Vehicle &vehicle, VehicleResult /*result*/) { waiting->helicopterAppeared(vehicle); });
    if (isAccepted) {
        waiting = this;
        vehicle_ = {}; /* the last one may still be there */
        step_ = Step::Coming;
    } else {
        showProblem("Wait for the last vehicle to appear.");
    }
}

/* It would fall down before its rotor turns, so it is held in the air until then. */
void AttackVehicle::helicopterAppeared(const Vehicle &vehicle) {
    constexpr int32_t mostGunners = 3;
    constexpr float warmUpSeconds = 7.0F;
    if (step_ != Step::Coming) {
        vehicle.remove();
        return;
    }
    if (!vehicle) {
        giveUp("The helicopter did not load. Try again.");
        return;
    }
    helicopter_.add(vehicle);
    vehicle_ = vehicle;
    vehicle_.setFrozen(true);
    vehicle_.startEngine();
    step_ = Step::Boarding;
    seat_ = seats::driver;
    lastSeat_ = clamp(vehicle_.insideSeatCount() + seats::driver, 1, mostGunners) - 1;
    hoverSeconds_ = warmUpSeconds;
}

void AttackVehicle::spawnRider() {
    constexpr Vec3 above = {.z = 1.0F};
    constexpr float distance = 3.0F; /* metres */
    const PersonRequest request = {
        .model = attackerModel(),
        .position = vehicle_.position() + (vehicle_.right().horizontal() * distance) + above,
        .forward = vehicle_.forward(),
    };
    if (requestPerson(request, [](const Person &person) { waiting->riderAppeared(person); })) {
        waiting = this;
    }
}

void AttackVehicle::riderAppeared(const Person &person) {
    if (step_ != Step::Boarding) {
        person.remove();
        return;
    }
    if (!person || !vehicle_) {
        person.remove();
        giveUp("The attackers did not get their vehicle. Try again.");
        return;
    }
    person.enter(vehicle_, seat_);
    addAttacker(person);
    order(person, seat_);
    if (seat_ < lastSeat_) {
        seat_++;
    } else {
        step_ = helicopter_.has(vehicle_) ? Step::Hovering : Step::None;
    }
}

void AttackVehicle::order(const Person &rider, int32_t seat) {
    if (seat == seats::driver) {
        vehicle_.startEngine();
        menu::natives::pedDriverSkill.call(rider, 1.0F);
        if (helicopter_.has(vehicle_)) {
            pilot_ = rider; /* gets the order at the controls */
            return;
        }
    }
    rider.attack(Player::current());
}

void AttackVehicle::giveUp(const char *reason) {
    step_ = Step::None;
    if (helicopter_.has(vehicle_)) {
        remove();
    }
    showProblem(reason);
}

void AttackVehicle::update() {
    constexpr Vec3 above = {.z = 20.0F}; /* metres */
    if (step_ == Step::None || step_ == Step::Coming) {
        return;
    }
    if (!vehicle_) {
        step_ = Step::None;
        return;
    }
    if (pilot_ && pilot_.vehicle() == vehicle_) {
        menu::natives::pedFlyAfter.call(pilot_, Player::current(), above);
        pilot_ = {};
    }
    hoverSeconds_ -= frameSeconds();
    if (step_ == Step::Boarding) {
        spawnRider();
    } else if (hoverSeconds_ <= 0.0F) {
        vehicle_.setFrozen(false);
        step_ = Step::None;
    }
}

bool AttackVehicle::remove() {
    helicopter_.forgetGone();
    step_ = Step::None;
    pilot_ = {};
    return helicopter_.removeAll();
}
