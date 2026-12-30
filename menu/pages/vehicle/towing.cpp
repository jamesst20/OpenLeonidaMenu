#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"

using namespace ol;

namespace {

Vehicle nearestTrailer() {
    constexpr float reach = 30.0F; /* metres */
    static Vehicle nearest;
    static float best;
    nearest = {};
    best = reach;
    eachNear(EntityKind::Vehicle, reach, [](const Entity &entity) {
        const Player player = Player::current();
        const Vehicle vehicle = entity.asVehicle();
        const float distance = vehicle.distanceTo(player);
        if (distance < best && vehicle != player.lastVehicle() && vehicle.seatCount() == 0) {
            nearest = vehicle;
            best = distance;
        }
    });
    return nearest;
}

void showResult() {
    if (Player::current().lastVehicle().hasTrailer()) {
        showHelp("The trailer is on.");
    } else {
        showProblem("The trailer does not fit on this vehicle.");
    }
}

void attach() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
        return;
    }
    if (vehicle.hasTrailer()) {
        showProblem("There is a trailer on this vehicle already.");
        return;
    }
    const Vehicle trailer = nearestTrailer();
    if (!trailer) {
        showProblem("There is no trailer close to you.");
        return;
    }
    vehicle.attachTrailer(trailer);
    Scheduler::later({.frames = 30}, showResult);
}

void detach() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (vehicle.hasTrailer()) {
        vehicle.detachTrailer();
    } else {
        showProblem("There is no trailer on this vehicle.");
    }
}

extern Page trailersPage;

void openTrailers(const Page & /*page*/) {
    static Catalog trailers;
    trailers = {
        .groups = vehicleGroups(),
        .choose = [](const CatalogEntry &entry) { spawnTrailer(vehicleOf(entry)); },
        .needs = needs<vehicleNeeds>,
        .areNames = true,
    };
    trailers.openGroup(trailersPage, static_cast<int32_t>(VehicleKind::Trailer));
}

Page trailersPage = {.title = "Get a trailer", .opened = openTrailers};

constexpr Item trailerItems[] = {
    Action("Attach nearest trailer", attach)
        .needs(needs<natives::vehicleAttachTrailer, natives::vehicleHasTrailer, nearbyNeeds>)
        .about("A trailer within 30 m; not every vehicle can pull every trailer"),
    Action("Detach trailer", detach)
        .needs(needs<natives::vehicleDetachTrailer, natives::vehicleHasTrailer>)
        .about("Lets go of the trailer behind you"),
    Submenu("Get a trailer", trailersPage)
        .foundBy("spawn")
        .about("Puts it 10 m in front of you, and you stay in your vehicle"),
};

} // namespace

const Rows trailerRows = trailerItems;
