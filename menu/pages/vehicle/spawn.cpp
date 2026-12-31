#include "vehicle/vehicle.hpp"

#include "common/game_lists.hpp"
#include "common/new_vehicle.hpp"
#include "common/spawned.hpp"
#include "common/vehicle_swap.hpp"
#include "vehicle/carry.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/looks.hpp"
#include "vehicle/owned.hpp"
#include "vehicle/partner_seat.hpp"
#include "vehicle/tuning.hpp"
#include "vehicle/ufo.hpp"
#include "vehicle/vehicle_card.hpp"

using namespace ol;

namespace {

bool spawnInside;
bool deletePrevious;
bool spawnInAir;
bool randomStyle;
bool customised;
bool isClean;
bool keepsDriving;

Vehicle lastSpawned;
void (*whenArrived)(const Vehicle &vehicle); /* for the one that is loading, or nullptr */
VehiclePart savedParts[mostWornParts];       /* for the vehicle that is loading */
int32_t savedPartCount;
plate::Text savedPlate;
Task dressing;
VehicleSwap swap;
Spawned<Vehicle, 8> shots;
Vec3 shotVelocity;

bool isAircraft(VehicleModel model) {
    const VehicleInfo *info = infoOf(model);
    return info && (info->kind == VehicleKind::Helicopter || info->kind == VehicleKind::Plane);
}

bool startsInAir(VehicleModel model) {
    return spawnInAir && spawnInside && isAircraft(model);
}

/* Some metres ahead of the player, and a bit above the ground, which a slope would otherwise hide a part of. */
VehicleRequest requestAhead(VehicleModel model, float distance) {
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    return {
        .model = model,
        .position = alongGround(player.position(), forward.horizontal() * distance) + above,
        .forward = forward,
        .seenFrom = player.position(),
    };
}

void startFlying(const Vehicle &vehicle) {
    constexpr float speed = 50.0F; /* metres per second */
    vehicle.startEngine();
    vehicle.setVelocity(vehicle.forward() * speed);
}

/* Tells the player when there is no new vehicle. */
void showResult(const Vehicle & /*vehicle*/, VehicleResult result) {
    if (result == VehicleResult::NotLoaded) {
        showProblem("The vehicle did not load. Try again.");
    } else if (result == VehicleResult::Refused) {
        showProblem("The game did not accept this vehicle.");
    }
}

void dress(const Vehicle &vehicle) {
    if (!vehicle) {
        return;
    }
    if (savedPartCount > 0) {
        vehicle.wear({savedParts, savedPartCount});
    } else if (customised) {
        customise(vehicle);
    } else if (randomStyle) {
        paintRandomly(vehicle);
    }
    plate::writeWhenReady(vehicle, savedPlate);
}

/* Not with the partner in it, who would be gone too, and not one that the player saved, with what is in it. */
bool removeWithoutPartner(const Vehicle &vehicle) {
    return !partnerSeat::isIn(vehicle) && !isSavedVehicle(vehicle) && vehicle.remove();
}

void setLast(const Vehicle &vehicle) {
    lastSpawned = vehicle;
    if (whenArrived) {
        whenArrived(vehicle);
    }
}

void spawned(const Vehicle &vehicle, VehicleResult result) {
    showResult(vehicle, result);
    if (!vehicle) {
        return;
    }
    const Vehicle previous = lastSpawned;
    setLast(vehicle);
    if (spawnInside) {
        const Person partner = partnerSeat::whoComesAlong();
        Player::current().enter(vehicle);
        partnerSeat::seat(partner, vehicle);
    }
    dressing = onceFinished([vehicle, previous] {
        if (deletePrevious) {
            removeWithoutPartner(previous); /* the player sat in it until now */
        }
        dress(vehicle);
    });
    if (startsInAir(static_cast<VehicleModel>(vehicle.model()))) {
        startFlying(vehicle);
    }
}

void wear(List<const VehiclePart> parts, const plate::Text &plateText) {
    savedPlate = plateText;
    savedPartCount = 0;
    for (const VehiclePart &part : parts) {
        savedParts[savedPartCount++] = part;
    }
}

/* --- On the move ----------------------------------------------------------------------------- */

constexpr auto keepDrivingNeeds = listOf<vehicleSwapNeeds, natives::vehicleHasTrailer>;

bool isFlying(const Vehicle &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    constexpr float standing = 3.0F; /* metres */
    return info && isAircraft(info->model) && vehicle.height() > standing;
}

/* One that stands is parked. An aircraft may also hover. */
bool isDriving(const Player &player) {
    constexpr float slowest = 1.5F; /* metres per second, a slow walk */
    const Vehicle vehicle = player.vehicle();
    return vehicle && menu::natives::pedSeat.call<int32_t>(player) == seats::driver &&
           (vehicle.speed() >= slowest || isFlying(vehicle));
}

/* What the player owns in the game, and what a mission or another script of the game needs. */
bool isToBeLeft(const Vehicle &vehicle) {
    if (isSavedVehicle(vehicle)) {
        return true;
    }
    return !isMadeByMenu(vehicle) && (mayBeOwned(vehicle) || !vehicle.isStreetLife());
}

constexpr const char *stillLoading = "Wait for the last vehicle to appear.";

/* Why the vehicle of the player cannot be replaced now, or nullptr. */
const char *reasonAgainst(const Vehicle &old, VehicleModel model) {
    const auto carrying = static_cast<carry::Mode>(carry::mode);
    if (old.hasTrailer() || carrying == carry::Mode::Roof || carrying == carry::Mode::Behind) {
        return "Let go of what you pull or carry first.";
    }
    if (!canTakeOver(old, model, startsInAir(model))) {
        return "It cannot go on from here. Stop first to get it.";
    }
    return nullptr;
}

void replaced(const VehicleSwap::Order &order, const Vehicle &vehicle, VehicleSwap::Result result) {
    if (result != VehicleSwap::Result::Done) {
        showProblem(reasonOf(result));
        return;
    }
    if (deletePrevious && lastSpawned != order.old) {
        removeWithoutPartner(lastSpawned);
    }
    setLast(vehicle);
}

bool replace(const Player &player, VehicleModel model, const VehicleVariant &look, List<const VehiclePart> parts,
             const plate::Text &plateText) {
    const Vehicle old = player.vehicle();
    if (const char *const reason = reasonAgainst(old, model)) {
        showProblem(reason);
        return false;
    }
    const bool isOrdered = swap.start({
        .old = old,
        .driver = player,
        .model = model,
        .look = look,
        .intoTheSky = startsInAir(model),
        .leavesOldOne = isToBeLeft(old),
        .dress = dress,
        .done = replaced,
    });
    if (isOrdered) {
        dressing.cancel();
        wear(parts, plateText);
    } else {
        showProblem(stillLoading);
    }
    return isOrdered;
}

void deleteLast() {
    if (isSavedVehicle(lastSpawned)) {
        showProblem("It is one of your saved vehicles. Let go of it first.");
    } else if (!removeWithoutPartner(lastSpawned)) {
        showProblem("There is nothing to remove, or you or your partner are in it.");
    }
}

LastUsed lastVehicles;

constexpr Setting settings[] = {
    {"last_vehicles", lastVehicles.numbers()},
    {"spawn_inside", spawnInside, true},
    {"spawn_with_partner", partnerSeat::isOn, false},
    {"delete_previous", deletePrevious, true},
    {"spawn_in_air", spawnInAir, false},
    {"spawn_random_style", randomStyle, false},
    {"spawn_customised", customised, false},
    {"spawn_clean", isClean, true},
    {"spawn_keeps_driving", keepsDriving, false},
};

void chooseVehicle(const CatalogEntry &entry) {
    const VehicleModel model = vehicleOf(entry);
    lastVehicles.add(entry);
    getVehicle(model, isClean ? cleanLookOf(model) : VehicleVariant{});
}

void writeFacts(PictureFacts &out, const CatalogEntry &entry) {
    VehicleCard{.model = vehicleOf(entry)}.write(out);
}

void openGroups(const Page & /*page*/) {
    static Catalog vehicles;
    vehicles = {
        .groups = vehicleGroups(),
        .choose = chooseVehicle,
        .needs = needs<vehicleNeeds>,
        .usesFoundBy = true, /* a search for a make lists its vehicles here, and not once more for each other list */
        .areNames = true,
        .lastUsed = &lastVehicles,
        .factsOf = writeFacts,
    };
    vehicles.open(spawnPage);
}

constexpr Item optionItems[] = {
    Toggle("Put me in it", spawnInside).foundBy("spawn inside warp").about("You sit in every vehicle that you get"),
    Toggle("Bring my partner", partnerSeat::isOn)
        .partOf(spawnInside)
        .foundBy("jason lucia passenger escape")
        .needs(needs<partnerSeat::needed>)
        .about("Jason or Lucia sits beside you at once when they are with you"),
    Toggle("Keep driving when I switch", keepsDriving)
        .partOf(spawnInside)
        .foundBy("replace swap speed on the move")
        .needs(needs<keepDrivingNeeds>)
        .about("While you drive, the new vehicle takes over at the same speed, with everybody in it"),
    Toggle("Aircraft start in the air", spawnInAir)
        .foundBy("spawn")
        .needs(needs<natives::entitySetVelocity, natives::vehicleKeepEngine, natives::vehicleStartEngine>)
        .about("They start 100 m up and already fly; needs Put me in it"),
    Toggle("Remove the one before", deletePrevious)
        .foundBy("delete previous spawn")
        .about("The last vehicle you got goes away when you get a new one"),
    Toggle("Random colour", randomStyle)
        .needs(needs<Vehicle::partNeeds>)
        .about("Every vehicle you get has a random colour"),
    Toggle("Random parts", customised)
        .foundBy("customised customized")
        .needs(needs<Vehicle::partNeeds>)
        .about("Also a random colour and the best performance"),
    Toggle("Clean vehicles", isClean)
        .foundBy("cars dirt")
        .about("No dirt, rust or company logos; ready-made versions keep theirs"),
};

constexpr Item deleteSpawnItems[] = {
    Action("Remove the last one I got", deleteLast)
        .foundBy("delete spawned")
        .needs(needs<Entity::removeNeeds>)
        .about("Not while you or your partner sit in it"),
};

} // namespace

bool isMadeByMenu(const Vehicle &vehicle) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Entity &made : madeEntities()) {
        if (made == vehicle) {
            return true;
        }
    }
    return false;
}

bool getVehicle(VehicleModel model, const VehicleVariant &look, List<const VehiclePart> parts,
                const plate::Text &plateText, void (*arrived)(const Vehicle &vehicle)) {
    const Player player = Player::current();
    bool isOrdered = false;
    if (keepsDriving && spawnInside && !ufoOn && areKnown(needs<keepDrivingNeeds>) && isDriving(player)) {
        isOrdered = replace(player, model, look, parts, plateText);
    } else {
        isOrdered = spawnVehicle(model, look, parts, plateText);
        if (!isOrdered) {
            showProblem(stillLoading);
        }
    }
    if (isOrdered) {
        whenArrived = arrived;
    }
    return isOrdered;
}

bool spawnVehicle(VehicleModel model, const VehicleVariant &look, List<const VehiclePart> parts,
                  const plate::Text &plateText) {
    constexpr float distance = 6.0F; /* metres */
    constexpr Vec3 sky = {.z = 100.0F};
    VehicleRequest request = requestAhead(model, distance);
    request.look = look;
    if (startsInAir(model)) {
        request.inTheAir = true;
        request.position += sky;
    }
    if (!requestVehicle(request, spawned)) {
        return false;
    }
    whenArrived = nullptr;
    dressing.cancel();
    swap.cancel();
    wear(parts, plateText);
    if (deletePrevious) {
        removeWithoutPartner(lastSpawned);
    }
    return true;
}

void spawnTrailer(VehicleModel model) {
    constexpr float distance = 10.0F; /* metres */
    requestVehicle(requestAhead(model, distance), showResult);
}

void shootVehicle(VehicleModel model, const Vec3 &from, const Vec3 &velocity) {
    const VehicleRequest request = {.model = model, .position = from, .forward = velocity, .inTheAir = true};
    const bool isAccepted = requestVehicle(request, [](const Vehicle &vehicle, VehicleResult /*result*/) {
        if (vehicle) {
            vehicle.setVelocity(shotVelocity);
            shots.add(vehicle);
        }
    });
    if (isAccepted) {
        shotVelocity = velocity;
    }
}

const Feature spawnFeature = {
    .settings = settings,
    .init =
        [] {
            lastSpawned = {};
            whenArrived = nullptr;
            swap.forget();
            partnerSeat::forget();
        },
    .frame =
        [] {
            swap.update();
            partnerSeat::update();
            if (swap.isBusy()) {
                showWorking();
            }
        },
    .stop =
        [] {
            swap.cancel();
            partnerSeat::release();
            return !swap.isBusy();
        },
};

Page spawnPage = {.title = "All vehicles", .opened = openGroups, .keepsRows = true};

const Page spawnOptionsPage = {.title = "When I get one", .items = optionItems};

const Rows deleteSpawnRows = deleteSpawnItems;
