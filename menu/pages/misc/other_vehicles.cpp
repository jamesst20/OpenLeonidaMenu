#include "misc/other_vehicles.hpp"

#include "common/game_lists.hpp"
#include "vehicle/vehicle_card.hpp"

using namespace ol;

namespace traffic {

namespace {

VehicleModel chosen = VehicleModel::None; /* or a random one */

VehicleSwap swap;
NearbyPick *page; /* that they were picked on */
NearbyPick::Entities waiting;
NearbyPick::Entities changed; /* as the game takes them for those of a mission now */
bool isWorking;
bool isAnyChanged;
const char *problem; /* the last one */

/* --- Which vehicles -------------------------------------------------------------------------- */

constexpr VehicleKind lastOnRoads = VehicleKind::Military; /* the kinds up to here drive */

bool isOnRoads(VehicleModel model) {
    const VehicleInfo *const info = infoOf(model);
    return info && info->kind <= lastOnRoads;
}

/* One with seats behind the driver when somebody sits there. */
VehicleModel randomModel(bool needsBackSeats) {
    using enum VehicleKind;
    constexpr VehicleKind any[] = {
        Super, Sports, Muscle, Coupe, Sedan, Compact, Suv, Pickup, OffRoad, Van, Truck, Service, Emergency,
    };
    constexpr VehicleKind large[] = {Sedan, Suv};
    const List<const VehicleKind> kinds = needsBackSeats ? List<const VehicleKind>(large) : any;
    const List<const VehicleInfo> vehicles = vehiclesOf(kinds[randomBelow(kinds.size())]);
    return vehicles[randomBelow(vehicles.size())].model;
}

VehicleModel modelFor(const Riders &riders) {
    if (chosen != VehicleModel::None) {
        return chosen;
    }
    bool needsBackSeats = false;
    for (const Rider &rider : riders) {
        needsBackSeats = needsBackSeats || rider.seat > seats::passenger;
    }
    return randomModel(needsBackSeats);
}

/* Why it stays as it is, or nullptr. */
const char *reasonAgainst(const Vehicle &vehicle, const Riders &riders) {
    if (!vehicle) {
        return "The vehicle is gone.";
    }
    if (vehicle == Player::current().vehicle()) {
        return "You sit in this one.";
    }
    if (!isOnRoads(static_cast<VehicleModel>(vehicle.model()))) {
        return "This only works for vehicles on the road.";
    }
    if (!vehicle.isStreetLife() && !changed.has(vehicle)) {
        return "It is yours, or a mission needs it.";
    }
    if (riders.isEmpty() || riders[0].seat != seats::driver) {
        return "Nobody drives it.";
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Rider &rider : riders) {
        if (rider.person.isFromMission()) {
            return "Somebody from a mission sits in it, or a friend of yours.";
        }
    }
    return nullptr;
}

/* --- One after the other --------------------------------------------------------------------- */

void remember(const Vehicle &vehicle) {
    for (int32_t i = changed.size() - 1; i >= 0; i--) {
        if (!changed[i]) {
            changed.remove(i);
        }
    }
    if (changed.isFull()) {
        changed.remove(0);
    }
    changed.add(vehicle);
}

void done(const VehicleSwap::Order &order, const Vehicle &vehicle, VehicleSwap::Result result) {
    if (result != VehicleSwap::Result::Done) {
        problem = reasonOf(result);
        return;
    }
    isAnyChanged = true;
    menu::natives::pedDriveAround.call(order.driver, vehicle, driveSpeed, driveStyle, 0);
    vehicle.letGo();
    remember(vehicle);
    page->follow(order.old, vehicle);
}

/* Returns false while another vehicle still loads. */
bool changeNext() {
    const Vehicle vehicle = waiting[0].asVehicle();
    const Riders riders = ridersOf(vehicle);
    if (const char *const reason = reasonAgainst(vehicle, riders)) {
        problem = reason;
        return true;
    }
    return swap.start({.old = vehicle, .driver = riders[0].person, .model = modelFor(riders), .done = done});
}

/* --- The page to choose from ----------------------------------------------------------------- */

void choose(const CatalogEntry &entry) {
    chosen = vehicleOf(entry);
    showHelp(entry.name);
}

constexpr Item randomItem = Action("Random", [] {
                                chosen = VehicleModel::None;
                                showHelp("Random");
                            }).about("Everybody gets a different one");

void openGroups(const Page & /*page*/) {
    static Catalog vehicles;
    vehicles = {
        .groups = {vehicleGroups().begin(), static_cast<int32_t>(lastOnRoads) + 1},
        .choose = choose,
        .above = &randomItem,
        .areNames = true,
        .factsOf = [](PictureFacts &out,
                      const CatalogEntry &entry) { VehicleCard{.model = vehicleOf(entry)}.write(out); },
    };
    vehicles.open(newVehiclePage);
}

} // namespace

Page newVehiclePage = {.title = "Their new vehicle", .opened = openGroups, .keepsRows = true};

void writeNewVehicle(TextWriter &out) {
    const VehicleInfo *const info = infoOf(chosen);
    out.append(info ? RowText(Name{nameOf(*info)}) : "Random");
}

void changeVehicles(NearbyPick &pick) {
    if (isWorking) {
        showProblem("Wait until the last ones are done.");
        return;
    }
    page = &pick;
    waiting = pick.chosen();
    isAnyChanged = false;
    problem = nullptr;
    isWorking = !waiting.isEmpty();
    if (!isWorking) {
        showProblem("There is nothing nearby to use this on.");
    }
}

void update() {
    swap.update();
    if (!isWorking) {
        return;
    }
    if (!swap.isBusy() && !waiting.isEmpty() && changeNext()) {
        waiting.remove(0);
    }
    if (swap.isBusy() || !waiting.isEmpty()) {
        showWorking();
        return;
    }
    isWorking = false;
    if (!isAnyChanged) {
        showProblem(problem);
    }
}

void forget() {
    isWorking = false;
    waiting.clear();
    changed.clear();
    swap.forget();
}

bool stop() {
    isWorking = false;
    waiting.clear();
    swap.cancel();
    return !swap.isBusy();
}

} // namespace traffic
