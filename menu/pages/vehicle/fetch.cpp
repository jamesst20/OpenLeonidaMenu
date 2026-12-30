#include "vehicle/fetch.hpp"

#include "teleport/teleport.hpp"

using namespace ol;

namespace {

enum class Step : uint8_t { None, Going, GettingIn };

constexpr uint32_t patience = 150; /* frames */

Step step;
Vec3 place;
Vehicle fetched;
uint32_t waited;

void next(Step itsStep) {
    step = itsStep;
    waited = 0;
}

void giveUp(const char *reason) {
    next(Step::None);
    Player::teleportBack();
    showProblem(reason);
}

void getIn(const Player &player) {
    constexpr float pushedAway = 10.0F; /* metres: the mark stays where it was parked */
    fetched = vehicleAt(place, nullptr, pushedAway);
    if (fetched && fetched.isSeatFree(seats::driver)) {
        player.enter(fetched);
        next(Step::GettingIn);
    } else if (++waited > patience) {
        giveUp("The vehicle is not there.");
    }
}

void comeBack(const Player &player) {
    if (player.vehicle() == fetched) {
        next(Step::None);
        Player::teleportBack();
    } else if (++waited > patience) {
        giveUp("You could not get in the vehicle.");
    }
}

void frame() {
    const Player player = Player::current();
    if (step == Step::None || Player::isTeleporting()) {
        return;
    }
    if (!player || !player.isAlive()) {
        next(Step::None);
    } else if (step == Step::Going) {
        getIn(player);
    } else {
        comeBack(player);
    }
}

} // namespace

Vehicle vehicleAt(const Vec3 &itsPlace, const VehicleModel *model, float reach) {
    float closest = reach * reach;
    Vehicle found;
    for (const uintptr_t object : EntityList(EntityKind::Vehicle)) {
        const float distance = itsPlace.distanceSquared(objectPosition(object));
        const Vehicle vehicle = Entity::of(object).asVehicle();
        if (distance <= closest && (!model || static_cast<VehicleModel>(vehicle.model()) == *model)) {
            closest = distance;
            found = vehicle;
        }
    }
    return found;
}

void fetchVehicle(const Vec3 &itsPlace) {
    constexpr Vec3 beside = {.x = 3.0F};
    if (Player::current().vehicle()) {
        showProblem("Get out of your vehicle first.");
        return;
    }
    place = itsPlace;
    if (step == Step::None && teleportToMark(place + beside)) {
        next(Step::Going);
    }
}

const Feature fetchFeature = {.init = [] { next(Step::None); }, .frame = frame};
