#include "vehicle/personal.hpp"

#include "common/bring_vehicle.hpp"
#include "common/new_vehicle.hpp"
#include "vehicle/part_room.hpp"
#include "vehicle/saved_car.hpp"

using namespace ol;

namespace {

Vehicle vehicle;
int32_t mark;   /* on the map, or 0 */
SavedCar saved; /* to make it again when it is gone, also after a restart */

/* A script of the game that has it may need it, and keeps it as well. */
void keep() {
    if (!vehicle.isFromMission()) {
        vehicle.keep();
    }
}

void removeMark() {
    if (mark != 0) {
        menu::natives::markRemove.call(&mark);
        mark = 0;
    }
}

void addMark() {
    constexpr uint32_t style = 0xd5287ecc; /* also the key of its name */
    removeMark();
    keep();
    mark = menu::natives::markAddFor.call<int32_t>(style, vehicle, style, 0, Handle{}, 0);
    if (mark != 0) {
        menu::natives::markName.call(mark, style);
    }
}

/* In front of the player when there is no free place. */
Vec3 placeNear(const Player &player) {
    constexpr float ahead = 5.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    Vec3 place;
    if (!findRoomForVehicle(player, player, place)) {
        place = alongGround(player.position(), player.forward().horizontal() * ahead);
    }
    return place + above;
}

void made(const Vehicle &again, VehicleResult /*result*/) {
    if (!again) {
        showProblem("Your personal vehicle did not load. Try again.");
        return;
    }
    onceFinished([again] {
        if (const List<VehiclePart> parts = saved.parts(partRoom); again && parts.size() > 0) {
            again.wear(parts);
        }
    });
    vehicle = again;
    addMark();
}

void makeAgain(const Player &player) {
    const VehicleRequest request = {
        .model = saved.model(),
        .position = placeNear(player),
        .forward = player.forward(),
    };
    if (!requestVehicle(request, made)) {
        showProblem("Wait for the last vehicle to appear.");
    }
}

void frame() {
    constexpr uint32_t second = 30; /* frames */
    if (mark == 0) {
        return;
    }
    if (!vehicle) { /* it is gone */
        removeMark();
        vehicle = {};
    } else if (pacedFrames() % second == 0) {
        keep(); /* a script may have let go of it */
    }
}

/* It may have other parts since. */
void left(const Vehicle &last) {
    if (last && last == vehicle && areKnown(needs<Vehicle::partNeeds>)) {
        saved.save(last);
    }
}

constexpr Events events = {.vehicleLeft = left};

const Setting settings[] = {
    {"personal_vehicle", saved.numbers()},
};

} // namespace

namespace personal {

void choose() {
    const Vehicle chosen = Player::current().lastVehicle();
    if (!chosen) {
        showProblem("Get in a vehicle first.");
        return;
    }
    vehicle = chosen;
    addMark();
    if (areKnown(needs<Vehicle::partNeeds>)) {
        saved.save(vehicle);
    }
    showHelp("This is your personal vehicle now.");
}

void bring() {
    const Player player = Player::current();
    if (!vehicle && !saved.isEmpty() && areKnown(needs<vehicleNeeds, Vehicle::partNeeds>)) {
        makeAgain(player);
        return;
    }
    if (!vehicle) {
        showProblem("You have no personal vehicle.");
        return;
    }
    bringVehicle(vehicle);
}

void forget() {
    removeMark();
    vehicle = {};
    saved.clear();
}

bool isIt(const Vehicle &other) {
    return other && other == vehicle;
}

VehicleCard card() {
    return vehicle ? VehicleCard::of(vehicle) : VehicleCard{.model = saved.model()};
}

} // namespace personal

const Feature personalFeature = {
    .settings = settings,
    .init =
        [] {
            vehicle = {};
            mark = 0;
        },
    .frame = frame,
    .events = &events,
};
