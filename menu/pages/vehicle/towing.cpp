#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"

using namespace ol;

namespace {

uint32_t checkAt; /* the frame, or 0 */

bool hasTrailer(const Vehicle &vehicle) {
    return vehicle && menu::natives::vehicleHasTrailer.call<bool>(vehicle);
}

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

void attach() {
    constexpr uint32_t attachFrames = 30;
    const Vehicle vehicle = Player::current().lastVehicle();
    if (!vehicle) {
        showHelp("Get into a vehicle first.");
        return;
    }
    if (hasTrailer(vehicle)) {
        showHelp("There is a trailer on this vehicle already.");
        return;
    }
    const Vehicle trailer = nearestTrailer();
    if (!trailer) {
        showHelp("There is no trailer close to you.");
        return;
    }
    menu::natives::vehicleAttachTrailer.call(vehicle, trailer, 0);
    checkAt = frameNumber() + attachFrames;
}

void detach() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (hasTrailer(vehicle)) {
        menu::natives::vehicleDetachTrailer.call(vehicle);
    } else {
        showHelp("There is no trailer on this vehicle.");
    }
}

void frame() {
    if (checkAt != 0 && frameNumber() == checkAt) {
        checkAt = 0;
        showHelp(hasTrailer(Player::current().lastVehicle()) ? "The trailer is on."
                                                             : "The trailer does not fit on this vehicle.");
    }
}

extern Page trailersPage;

void openTrailers(const Page & /*page*/) {
    static Catalog trailers;
    trailers = {
        .groups = vehicleGroups(),
        .choose = [](const CatalogEntry &entry) { spawnTrailer(vehicleOf(entry)); },
        .needs = needs<vehicleNeeds>,
    };
    trailers.openGroup(trailersPage, static_cast<int32_t>(VehicleKind::Trailer));
}

Page trailersPage = {.title = "Spawn a trailer", .opened = openTrailers};

constexpr Item items[] = {
    Action("Attach nearest trailer", attach)
        .needs(needs<menu::natives::vehicleAttachTrailer, menu::natives::vehicleHasTrailer, nearbyNeeds>),
    Action("Detach trailer", detach)
        .needs(needs<menu::natives::vehicleDetachTrailer, menu::natives::vehicleHasTrailer>),
    Submenu("Spawn a trailer", trailersPage),
};

} // namespace

const Feature towingFeature = {.init = [] { checkAt = 0; }, .frame = frame};

const Page towingPage = {.title = "Towing", .items = items};
