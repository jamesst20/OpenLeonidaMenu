#include "vehicle/vehicle.hpp"

#include "common/common.hpp"

using namespace ol;

namespace {

bool unbreakable;
bool repairsItself;
bool endlessFuel;
bool boosts;
bool jumps;
bool strongEngine;
bool dropsTrackers;
bool showsSpeed;
bool entersNew;
bool removesOld;
bool isLow;
bool hasSiren;
bool hasFullBeam;
int32_t boostPower;
int32_t enginePower;
int32_t speedUnit;

constexpr IntRange boostRange = {.min = 10, .max = 100, .step = 10, .initial = 30};
constexpr IntRange engineRange = {.min = 10, .max = 200, .step = 10, .initial = 50};
constexpr const char *unitNames[] = {"km/h", "mph", nullptr};

EntitySwitch protection(unbreakable, [](const Entity &entity, bool on) { entity.setInvincible(on); });
EntitySwitch lowering(isLow, [](const Entity &entity, bool on) { menu::natives::vehicleLower.call(entity, on); });
EntitySwitch siren(hasSiren, [](const Entity &entity, bool on) { menu::natives::vehicleSiren.call(entity, on); });
EntitySwitch beam(hasFullBeam, [](const Entity &entity, bool on) { menu::natives::vehicleFullBeam.call(entity, on); });

/* --- While driving ----------------------------------------------------------------------------- */

void drive(const Vehicle &vehicle) {
    constexpr float topSpeed = 140.0F;  /* metres per second: the world does not load faster */
    constexpr float onTheGround = 2.5F; /* metres */
    constexpr float enginePart = 0.1F;  /* metres per second squared, for each percent */
    constexpr float jumpSpeed = 7.0F;
    const Input &pad = padInput();
    const Vec3 velocity = vehicle.velocity();
    const Vec3 ahead = vehicle.forward();
    const float seconds = frameSeconds();
    if (boosts && pad.isHeld(buttons::l3) && velocity.length() < topSpeed) {
        vehicle.push(ahead, static_cast<float>(boostPower) * seconds);
    } else if (strongEngine && pad.isHeld(buttons::r2) && !pad.isHeld(buttons::l2) && velocity.dot(ahead) > 1.0F &&
               velocity.length() < topSpeed && vehicle.height() < onTheGround) {
        vehicle.push(ahead, static_cast<float>(enginePower) * enginePart * seconds);
    }
    if (jumps && pad.isPressed(buttons::r3) && !pad.isHeld(buttons::padRight)) {
        vehicle.push({.z = 1.0F}, jumpSpeed);
    }
}

void drawSpeed(const Vehicle &vehicle) {
    constexpr TextBox box = {.x = 1720.0F, .y = 1960.0F, .width = 400.0F, .height = 90.0F, .align = Align::Center};
    constexpr float toUnit[] = {3.6F, 2.23694F};
    char number[16];
    char unit[16];
    TextWriter(number).append(static_cast<int32_t>(vehicle.speed() * toUnit[speedUnit]));
    TextWriter(unit).append(" ", unitNames[speedUnit]);
    const TextSpan spans[] = {
        {.text = number, .size = 64, .color = 0xFFFFFF},
        {.text = unit, .size = 30, .color = 0xD2D2D2},
    };
    showOverlayText(box, spans);
}

void removeTracker(const Vehicle &vehicle) {
    menu::natives::vehicleTracker.call(vehicle, false);
    menu::natives::vehicleAlarm.call(vehicle, false);
}

void frame() {
    constexpr uint32_t fuelFrames = 30;
    constexpr uint32_t repairFrames = 90;
    const Vehicle vehicle = currentVehicle();
    protection.update(vehicle);
    lowering.update(vehicle);
    siren.update(vehicle);
    beam.update(vehicle);
    if (!vehicle) {
        return;
    }
    if (endlessFuel && isEvery(fuelFrames)) {
        vehicle.setFuel(1.0F);
    }
    if (repairsItself && !unbreakable && isEvery(repairFrames)) {
        vehicle.repair();
    }
    if (!isMenuOpen() && !Player::isTeleporting()) {
        drive(vehicle);
    }
    if (showsSpeed) {
        drawSpeed(vehicle);
    }
}

constexpr Events events = {
    .vehicleEntered =
        [](const Vehicle &vehicle) {
            if (dropsTrackers) {
                removeTracker(vehicle);
            }
        },
};

/* --- Things to do with the vehicle ------------------------------------------------------------- */

/* The one the player is in, or the last one. */
template <void (*use)(const Vehicle &vehicle)> void withVehicle() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        use(vehicle);
    } else {
        showHelp("You have not used a vehicle yet, or it is gone.");
    }
}

void makeLikeNew(const Vehicle &vehicle) {
    vehicle.repair();
    vehicle.wash();
    vehicle.setFuel(1.0F);
    if (unbreakable && vehicle == currentVehicle()) {
        vehicle.setInvincible(true); /* the repair ended it */
    }
}

void turnUpright(const Vehicle &vehicle) {
    vehicle.setVelocity({});
    vehicle.putOnGround();
}

void bring(const Vehicle &vehicle) {
    constexpr float beside = 4.0F;
    const Player player = Player::current();
    if (vehicle == player.vehicle()) {
        return;
    }
    vehicle.setPosition(alongGround(player.position(), player.forward().horizontal().normalized() * beside) +
                        Vec3{.z = 1.0F});
    vehicle.putOnGround();
}

void own(const Vehicle &vehicle) {
    constexpr int32_t open = 1;
    removeTracker(vehicle);
    menu::natives::vehicleLock.call(vehicle, open);
    menu::natives::vehicleOwner.call(vehicle, Player::current());
    menu::natives::playerAddVehicle.call(0, vehicle, true);
    showHelp("It is yours now. Drive it to a mod shop to keep it for good.");
}

void openDoors(const Vehicle &vehicle) {
    constexpr int32_t mostDoors = 8; /* with the bonnet and the boot */
    if (!menu::natives::vehicleHasDoor.isKnown()) {
        constexpr int32_t usualDoors = 6; /* the game leaves out those that are not there */
        for (int32_t door = 0; door < usualDoors; door++) {
            menu::natives::vehicleOpenDoor.call(vehicle, door, false, false);
        }
        return;
    }
    for (int32_t door = 0; door < mostDoors; door++) {
        if (menu::natives::vehicleHasDoor.call<bool>(vehicle, door)) {
            menu::natives::vehicleOpenDoor.call(vehicle, door, false, false);
        }
    }
}

void shutDoors(const Vehicle &vehicle) {
    menu::natives::vehicleShutDoors.call(vehicle, false);
}

void stopNow(const Vehicle &vehicle) {
    vehicle.setVelocity({});
}

void remove(const Vehicle &vehicle) {
    if (!vehicle.remove()) {
        showHelp("Get out of it first.");
    }
}

/* --- New vehicles ------------------------------------------------------------------------------ */

Vehicle lastMade;

void useNew(const Vehicle &vehicle, VehicleResult result) {
    if (result != VehicleResult::Made) {
        showHelp(result == VehicleResult::NotLoaded ? "The game could not load it. Try again."
                                                    : "The game did not make it. There may be too many vehicles.");
        return;
    }
    const Vehicle old = lastMade;
    lastMade = vehicle;
    if (entersNew) {
        const Player player = Player::current();
        const Vec3 speed = player.velocity();
        player.enter(vehicle);
        if (const VehicleInfo *info = infoOf(static_cast<VehicleModel>(vehicle.model()));
            info && (info->kind == VehicleKind::Plane || info->kind == VehicleKind::Helicopter)) {
            vehicle.startEngine();
            vehicle.setVelocity(speed);
        }
    }
    if (removesOld && old) {
        /* The player leaves it first, which may need some tries. */
        Scheduler::later({.seconds = 4.5F}, [old] { old.remove(); });
    }
}

void spawn(const CatalogEntry &entry) {
    constexpr float ahead = 7.0F;
    const Player player = Player::current();
    const Vec3 forward = player.forward().horizontal().normalized();
    const VehicleRequest request = {
        .model = static_cast<VehicleModel>(entry.id),
        .position = alongGround(player.position(), forward * ahead) + Vec3{.z = 1.0F},
        .forward = entersNew ? forward : player.right(),
    };
    if (!requestVehicle(request, useNew)) {
        showHelp("Wait for the last one to appear.");
    }
}

constexpr int32_t mostListed = 420;
CatalogEntry entries[mostListed];
CatalogGroup groups[vehicleKinds];

uint32_t iconOf(VehicleKind kind) {
    switch (kind) {
    case VehicleKind::Super:
    case VehicleKind::Sports: return icons::carSport;
    case VehicleKind::Pickup:
    case VehicleKind::OffRoad: return icons::pickup;
    case VehicleKind::Van: return icons::van;
    case VehicleKind::Motorcycle: return icons::motorcycle;
    case VehicleKind::Bicycle: return icons::bicycle;
    case VehicleKind::Truck:
    case VehicleKind::Trailer: return icons::truck;
    case VehicleKind::Service: return icons::bus;
    case VehicleKind::Emergency: return icons::ambulance;
    case VehicleKind::Boat: return icons::boat;
    case VehicleKind::Helicopter: return icons::helicopter;
    case VehicleKind::Plane: return icons::plane;
    case VehicleKind::Train: return icons::train;
    default: return icons::carSide;
    }
}

const char *gameNameOf(const CatalogEntry &entry) {
    const VehicleInfo *info = infoOf(static_cast<VehicleModel>(entry.id));
    return info ? nameOf(*info) : nullptr;
}

extern Page spawnPage;

void openSpawner(const Page & /*page*/) {
    static Catalog catalog;
    int32_t used = 0;
    for (int32_t number = 0; number < vehicleKinds; number++) {
        const auto kind = static_cast<VehicleKind>(number);
        const int32_t first = used;
        for (const VehicleInfo &info : vehiclesOf(kind)) {
            if (used < mostListed) {
                entries[used++] = {
                    .name = info.englishName, .id = static_cast<uint64_t>(info.model), .picture = info.picture};
            }
        }
        groups[number] = {.name = nameOf(kind), .icon = iconOf(kind), .entries = {&entries[first], used - first}};
    }
    catalog = {.groups = groups, .choose = spawn, .needs = needs<vehicleNeeds>, .gameNameOf = gameNameOf};
    catalog.open(spawnPage);
}

Page spawnPage = {.title = "Get a vehicle", .opened = openSpawner};

/* --- The page ---------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"vehicle_unbreakable", unbreakable, false},
    {"vehicle_repairs", repairsItself, false},
    {"vehicle_fuel", endlessFuel, false},
    {"vehicle_boosts", boosts, false},
    {"vehicle_boost_power", boostPower, boostRange},
    {"vehicle_engine", strongEngine, false},
    {"vehicle_engine_power", enginePower, engineRange},
    {"vehicle_jumps", jumps, false},
    {"vehicle_trackers", dropsTrackers, false},
    {"vehicle_shows_speed", showsSpeed, false},
    {"vehicle_speed_unit", speedUnit, unitNames, 0},
    {"vehicle_enters_new", entersNew, true},
    {"vehicle_removes_old", removesOld, true},
    {"vehicle_low", isLow, false},
    {"vehicle_siren", hasSiren, false},
    {"vehicle_full_beam", hasFullBeam, false},
};

constexpr Item items[] = {
    Submenu("Get a vehicle", spawnPage).icon(icons::carKey),
    Toggle("Get in at once", entersNew),
    Toggle("Remove the last one I got", removesOld),
    Submenu("Change parts and paint", partsPage).icon(icons::carGear),
    Section("Care"),
    Action("Repair, wash and refuel", withVehicle<makeLikeNew>).icon(icons::wrench).needs(needs<Vehicle::repairNeeds>),
    Action("Turn it upright", withVehicle<turnUpright>).needs(needs<natives::vehicleOnGround>),
    Toggle("Unbreakable", unbreakable).needs(needs<Entity::invincibleNeeds>),
    Toggle("Repairs itself", repairsItself)
        .about("Every few seconds. Not needed while it is unbreakable.")
        .needs(needs<Vehicle::repairNeeds>),
    Toggle("Endless fuel", endlessFuel).icon(icons::battery).needs(needs<natives::vehicleSetFuel>),
    Section("Driving"),
    Toggle("Boost with L3", boosts).icon(icons::bolt).needs(needs<Entity::velocityNeeds>),
    Number("Boost power", boostPower, boostRange),
    Toggle("Stronger engine", strongEngine)
        .about("Speeds up faster and goes faster on the ground.")
        .needs(needs<Entity::velocityNeeds, natives::entityHeight>),
    Number("Engine power", enginePower, engineRange, "%"),
    Toggle("Jump with R3", jumps).needs(needs<Entity::velocityNeeds>),
    Action("Stop at once", withVehicle<stopNow>).needs(needs<Entity::velocityNeeds>),
    Toggle("Show the speed", showsSpeed).needs(needs<Entity::velocityNeeds>),
    Choice("Speed in", speedUnit, unitNames),
    Section("Ownership"),
    Action("Make it mine", withVehicle<own>)
        .icon(icons::lock)
        .about("Removes the tracker and the alarm, and makes it your own vehicle.")
        .needs(needs<menu::natives::vehicleTracker, menu::natives::vehicleAlarm, menu::natives::vehicleLock,
                     menu::natives::vehicleOwner, menu::natives::playerAddVehicle>),
    Action("Remove the tracker", withVehicle<removeTracker>)
        .needs(needs<menu::natives::vehicleTracker, menu::natives::vehicleAlarm>),
    Toggle("Always remove trackers", dropsTrackers)
        .about("From each vehicle that you get into.")
        .needs(needs<menu::natives::vehicleTracker, menu::natives::vehicleAlarm>),
    Action("Bring my last vehicle", withVehicle<bring>).needs(needs<natives::entityMove, natives::vehicleOnGround>),
    Action("Remove my last vehicle", withVehicle<remove>).needs(needs<Entity::removeNeeds>),
    Section("Doors and lights"),
    Action("Open all doors", withVehicle<openDoors>)
        .needs(needs<menu::natives::vehicleOpenDoor>),
    Action("Shut all doors", withVehicle<shutDoors>).needs(needs<menu::natives::vehicleShutDoors>),
    Toggle("Low suspension", isLow).needs(needs<menu::natives::vehicleLower>),
    Toggle("Siren", hasSiren).about("For vehicles that have one.").needs(needs<menu::natives::vehicleSiren>),
    Toggle("Full beam", hasFullBeam).needs(needs<menu::natives::vehicleFullBeam>),
};

} // namespace

const Feature vehicleFeature = {.settings = settings, .frame = frame, .events = &events};

const Page vehiclePage = {.title = "Vehicles", .items = items};
