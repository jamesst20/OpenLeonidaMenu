#include "bodyguard/bodyguard.hpp"

#include "bodyguard/parked_car.hpp"
#include "bodyguard/trail.hpp"
#include "common/new_vehicle.hpp"
#include "ol/angle.hpp"
#include "vehicle/garage.hpp"

using namespace ol;

namespace {

constexpr int32_t mostCars = 4;
constexpr int32_t mostRiders = 4;
constexpr float carLength = 12.0F; /* metres, with some room */

/* Like the player's own one for the first name, and for the last one from the garage. */
constexpr VehicleModel models[] = {
    VehicleModel::None,          VehicleModel::Granger,   VehicleModel::Baller,       VehicleModel::CavalcadeXL,
    VehicleModel::LandstalkerXL, VehicleModel::Buffalo19, VehicleModel::StreetBlazer, VehicleModel::None,
};
constexpr const char *modelNames[] = {
    "Same as mine", "Granger",       "Baller",         "Cavalcade XL", "Landstalker XL",
    "Buffalo 19",   "Street Blazer", "From my garage", nullptr,
};
static_assert(count(modelNames) == count(models) + 1, "one name for each model");
constexpr int32_t fromGarage = count(models) - 1;

bool isOn;
bool catchesUp;
int32_t model;
int32_t ridersPerCar;
int32_t spacing; /* metres */

Trail trail;

int32_t seatOf(int32_t rider) {
    return seats::driver + rider;
}

/* Puts it on its wheels there. */
void put(const Vehicle &vehicle, const Trail::Point &point) {
    natives::entitySetPosition.call(vehicle, point.position, headingOf(point.forward.x, point.forward.y), 0, 0, 0, 0);
    vehicle.putOnGround();
}

/* A car and the guards that belong to it, each in their own seat. The first one drives. */
class ConvoyCar {
  public:
    ConvoyCar() = default;
    ConvoyCar(const Vehicle &vehicle, bool isBorrowed)
        : vehicle_(vehicle), isBorrowed_(isBorrowed), since_(frameNumber()) {
        vehicle.setInvincible(true);
    }

    [[nodiscard]] const Vehicle &vehicle() const { return vehicle_; }
    [[nodiscard]] bool isDriver(const Person &guard) const { return riders_[0] == guard; }
    /* From the street, where it stays afterwards. */
    [[nodiscard]] bool isBorrowed() const { return isBorrowed_; }
    [[nodiscard]] bool isGivenUp() const { return step_ == Step::GivenUp; }
    [[nodiscard]] bool isUsed() const { return step_ == Step::Boarding || step_ == Step::Driving; }

    [[nodiscard]] bool has(const Person &guard) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const Person &rider : riders_) {
            if (rider == guard) {
                return true;
            }
        }
        return false;
    }

    /* Returns false when there is no seat for them. */
    bool add(const Person &guard, int32_t mostSeats);

    /* The dead stay in their seats, so a car without its driver is given up. */
    void forgetLost();

    /* Drives behind the target, or gets everybody into the car first. */
    void follow(const Vehicle &target, int32_t place);

    /* Lets everybody out once they are near the player, who is on foot. */
    void stopNear(const Player &player);

    void giveUp() {
        letOut();
        for (Person &rider : riders_) {
            rider = {};
        }
        vehicle_.setInvincible(false);
        step_ = Step::GivenUp;
        since_ = frameNumber();
    }

    /* Whether it was given up and can be taken away. */
    [[nodiscard]] bool isDone() const;

  private:
    enum class Step : uint8_t { Parked, Boarding, Driving, GivenUp };

    [[nodiscard]] bool isSeated(int32_t rider) const {
        return riders_[rider].vehicle() == vehicle_ &&
               menu::natives::pedSeat.call<int32_t>(riders_[rider]) == seatOf(rider);
    }

    [[nodiscard]] bool isAboard() const {
        for (int32_t i = 0; i < mostRiders; i++) {
            if (riders_[i] && !isSeated(i)) {
                return false;
            }
        }
        return true;
    }

    void letOut();
    void startBoarding();
    void board();
    void drive(const Vehicle &target, int32_t place);
    void catchUp(const Vehicle &target, int32_t place);
    [[nodiscard]] bool isStuck(const Vehicle &target);

    Vehicle vehicle_;
    bool isBorrowed_ = false;
    Person riders_[mostRiders]; /* empty for a free seat */
    Step step_ = Step::Parked;
    uint32_t since_ = 0;
    Vehicle target_; /* of the last order */
    int32_t distance_ = 0;
    uint32_t movedAt_ = 0;
    uint32_t droveAt_ = 0; /* or was near enough */
};

bool ConvoyCar::add(const Person &guard, int32_t mostSeats) {
    if (step_ == Step::GivenUp) {
        return false;
    }
    const int32_t seatCount = vehicle_.insideSeatCount();
    for (int32_t i = 0; i < mostSeats && i < seatCount; i++) {
        if (!riders_[i] && vehicle_.isSeatFree(seatOf(i))) {
            guard.stopFollowing();
            riders_[i] = guard;
            step_ = Step::Parked;
            return true;
        }
    }
    return false;
}

void ConvoyCar::forgetLost() {
    if (step_ == Step::GivenUp) {
        return;
    }
    const bool hasDriver = riders_[0] && riders_[0].isAlive();
    const bool isNew = riders_[0].handle() == Handle{};
    if (!hasDriver && !isNew) {
        giveUp();
        return;
    }
    for (Person &rider : riders_) {
        if (rider && !rider.isAlive()) {
            rider = {};
        }
    }
}

bool ConvoyCar::isDone() const {
    constexpr uint32_t longestFrames = 600; /* the dead do not get out */
    if (step_ != Step::GivenUp) {
        return false;
    }
    const int32_t seatCount = vehicle_.seatCount();
    for (int32_t i = 0; i < seatCount; i++) {
        if (!vehicle_.isSeatFree(seatOf(i))) {
            return frameNumber() - since_ > longestFrames;
        }
    }
    return true;
}

void ConvoyCar::letOut() {
    for (const Person &rider : riders_) {
        if (!rider || !rider.isAlive()) {
            continue;
        }
        if (rider.vehicle()) {
            menu::natives::pedLeaveVehicle.call(rider, 0, 0);
        }
        callGuard(rider);
    }
    step_ = Step::Parked;
}

/* They run to it when it is near. */
void ConvoyCar::startBoarding() {
    constexpr int32_t noLimit = -1;
    constexpr float pace = 2.0F;
    step_ = Step::Boarding;
    since_ = frameNumber();
    for (int32_t i = 0; i < mostRiders; i++) {
        if (riders_[i] && !isSeated(i)) {
            menu::natives::pedEnterVehicle.call(riders_[i], vehicle_, noLimit, seatOf(i), pace, 1);
        }
    }
}

/* Who is far away or takes too long gets there at once. */
void ConvoyCar::board() {
    constexpr uint32_t patience = 240; /* frames */
    constexpr float near = 20.0F;      /* metres */
    const bool isLate = frameNumber() - since_ > patience;
    droveAt_ = frameNumber(); /* nobody expects it to move yet */
    for (int32_t i = 0; i < mostRiders; i++) {
        const Person &rider = riders_[i];
        if (rider && !isSeated(i) && (isLate || rider.distanceTo(vehicle_) > near)) {
            rider.enter(vehicle_, seatOf(i));
        }
    }
}

void ConvoyCar::drive(const Vehicle &target, int32_t place) {
    constexpr float speed = 40.0F;
    constexpr int32_t style = 0x10003c; /* goes around others, and does not wait at lights */
    const int32_t distance = spacing * (place + 1);
    if (step_ == Step::Driving && target == target_ && distance == distance_) {
        return;
    }
    step_ = Step::Driving;
    target_ = target;
    distance_ = distance;
    droveAt_ = frameNumber();
    menu::natives::pedDriverSkill.call(riders_[0], 1.0F);
    menu::natives::pedFollowVehicle.call(riders_[0], vehicle_, target, speed, style, distance, 0);
}

/* Behind a wall, for example. */
bool ConvoyCar::isStuck(const Vehicle &target) {
    constexpr float near = 50.0F; /* metres */
    constexpr float slow = 1.0F;
    constexpr uint32_t patience = 300;
    if (vehicle_.speed() > slow || vehicle_.distanceTo(target) < near) {
        droveAt_ = frameNumber();
    }
    return frameNumber() - droveAt_ > patience;
}

void ConvoyCar::catchUp(const Vehicle &target, int32_t place) {
    constexpr float lost = 150.0F; /* metres */
    constexpr float nearest = 40.0F;
    constexpr uint32_t framesBetween = 300;
    const bool isLost = isStuck(target) || vehicle_.distanceTo(target) > lost;
    if (!catchesUp || !isLost || frameNumber() - movedAt_ < framesBetween) {
        return;
    }
    const float distance = nearest + (carLength * static_cast<float>(place));
    if (const Trail::Point *const point = trail.behind(target.position(), distance)) {
        put(vehicle_, *point);
        movedAt_ = frameNumber();
        target_ = {}; /* the order has to be given again */
    }
}

void ConvoyCar::follow(const Vehicle &target, int32_t place) {
    if (step_ == Step::GivenUp || !riders_[0]) {
        return;
    }
    if (!isAboard() && !areGuardsFighting()) {
        if (step_ != Step::Boarding) {
            startBoarding();
        }
        board();
    } else if (isSeated(0)) {
        catchUp(target, place);
        drive(target, place);
    }
}

void ConvoyCar::stopNear(const Player &player) {
    constexpr float near = 30.0F; /* metres */
    constexpr float slow = 4.0F;
    const bool hasArrived = vehicle_.distanceTo(player) < near && vehicle_.speed() < slow;
    if (step_ == Step::Boarding || (step_ == Step::Driving && hasArrived)) {
        letOut();
    }
}

FixedList<ConvoyCar, mostCars> cars;
bool isWaiting; /* for a new car */

/* What the car that loads will wear. */
VehiclePart newParts[mostWornParts];
int32_t newPartCount;

/* --- New cars -------------------------------------------------------------------------------- */

void giveUpAll() {
    for (ConvoyCar &car : cars) {
        car.giveUp();
    }
}

void appeared(const Vehicle &vehicle, VehicleResult /*result*/) {
    isWaiting = false;
    if (!vehicle) {
        isOn = false;
        giveUpAll();
        showProblem("The vehicle for your bodyguards did not load. Try another one.");
    } else if (!isOn || !cars.add(ConvoyCar(vehicle, false))) {
        vehicle.remove();
    } else if (newPartCount > 0) {
        const Task dressing = onceFinished([vehicle] {
            isWaiting = false;
            if (vehicle) {
                vehicle.wear({newParts, newPartCount});
            }
        });
        isWaiting = static_cast<bool>(dressing); /* the next car needs the same room */
    }
}

bool isForRoads(VehicleKind kind) {
    return kind <= VehicleKind::Military && kind != VehicleKind::Bicycle;
}

VehicleModel modelLike(const Vehicle &target) {
    const auto same = static_cast<VehicleModel>(target.model());
    const VehicleInfo *const info = infoOf(same);
    if (models[model] == VehicleModel::None && info && isForRoads(info->kind)) {
        return same;
    }
    return models[model] == VehicleModel::None ? VehicleModel::Granger : models[model];
}

/* Each car is the next one from the garage. */
VehicleModel takeFromGarage(const Vehicle &target) {
    const GarageVehicle saved = garageVehicle(cars.size());
    const VehicleInfo *const info = infoOf(saved.model);
    if (!info || !isForRoads(info->kind)) {
        return modelLike(target);
    }
    for (const VehiclePart &part : saved.parts) {
        newParts[newPartCount++] = part;
    }
    return saved.model;
}

/* Whether nothing stands between the vehicle and a place for another one. */
bool hasRoom(const Vehicle &vehicle, const Vec3 &way, float distance) {
    constexpr float halfLength = 3.0F; /* metres, of a large car */
    constexpr float halfWidth = 1.6F;
    constexpr Vec3 overTheKerb = {.z = 0.6F};
    const Vec3 from = vehicle.position() + overTheKerb;
    const Vec3 end = from + (way * (distance + halfLength));
    const Vec3 side = {.x = -way.y * halfWidth, .y = way.x * halfWidth};
    const Vec3 corners[] = {end, end + side, end - side};
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Vec3 &corner : corners) {
        RayEnd wall;
        if (castRay(from, corner, RayKind::Solid, vehicle, wall) && wall.hit) {
            return false;
        }
    }
    return true;
}

/* Behind it when there is room, or else on another side. */
Trail::Point placeNear(const Vehicle &target, float distance) {
    const Vec3 forward = target.forward().horizontal();
    const Vec3 right = target.right().horizontal();
    const Vec3 ways[] = {forward * -1.0F, right * -1.0F, right, forward};
    for (const Vec3 &way : ways) {
        if (hasRoom(target, way, distance)) {
            return {.position = target.position() + (way * distance), .forward = forward};
        }
    }
    return {.position = target.position() - (forward * distance), .forward = forward};
}

void requestCar(const Vehicle &target) {
    const float distance = carLength * static_cast<float>(cars.size() + 1);
    const Trail::Point *const onRoad = trail.behind(target.position(), distance);
    const Trail::Point start = onRoad ? *onRoad : placeNear(target, distance);
    newPartCount = 0;
    const VehicleModel wanted = model == fromGarage ? takeFromGarage(target) : modelLike(target);
    isWaiting = requestVehicle({.model = wanted, .position = start.position, .forward = start.forward}, appeared);
}

/* --- Everybody ------------------------------------------------------------------------------- */

const ConvoyCar *carOf(const Person &guard) {
    for (const ConvoyCar &car : cars) {
        if (car.has(guard)) {
            return &car;
        }
    }
    return nullptr;
}

/* As many as chosen, or more when there are not enough cars. */
int32_t seatsNeeded() {
    static int32_t guards;
    guards = 0;
    eachGuard([](const Person & /*guard*/) { guards++; });
    const int32_t least = (guards + mostCars - 1) / mostCars;
    return least > ridersPerCar ? least : ridersPerCar;
}

void giveSeat(const Person &guard) {
    const Vehicle ofPlayer = Player::current().vehicle();
    if (!guard.isAlive() || guard.vehicle() == ofPlayer || carOf(guard)) {
        return;
    }
    const int32_t mostSeats = seatsNeeded();
    for (ConvoyCar &car : cars) {
        if (car.add(guard, mostSeats)) {
            return;
        }
    }
    if (!isWaiting && !cars.isFull()) {
        requestCar(ofPlayer);
    }
}

/* Takes away the cars that nobody needs. */
void clean(const Vehicle &ofPlayer) {
    for (int32_t i = cars.size() - 1; i >= 0; i--) {
        ConvoyCar &car = cars[i];
        car.forgetLost();
        const bool isTaken = car.vehicle() == ofPlayer;
        if (!car.vehicle() || isTaken) {
            car.giveUp();
            cars.remove(i);
        } else if (car.isDone()) {
            if (!car.isBorrowed()) {
                car.vehicle().remove();
            }
            cars.remove(i);
        }
    }
}

void change() {
    trail.forget();
    if (!isOn) {
        giveUpAll();
    }
}

/* --- Cars from the street ---------------------------------------------------------------------- */

/* The last one that was made for them, whose guards can take another car. */
ConvoyCar *carToReplace() {
    for (int32_t i = cars.size() - 1; i >= 0; i--) {
        if (!cars[i].isBorrowed() && !cars[i].isGivenUp()) {
            return &cars[i];
        }
    }
    return nullptr;
}

bool hasGuardWithoutCar() {
    static bool found;
    found = false;
    eachGuard([](const Person &guard) { found = found || !carOf(guard); });
    return found;
}

bool isFreeForConvoy(const Vehicle &vehicle) {
    for (const ConvoyCar &car : cars) {
        if (car.vehicle() == vehicle) {
            return false;
        }
    }
    return vehicle != Player::current().lastVehicle();
}

void addNearestCar() {
    constexpr float nearest = 1.0F; /* metres */
    ConvoyCar *const old = carToReplace();
    if (cars.isFull()) {
        showProblem("The convoy has no room for another vehicle.");
        return;
    }
    if (!old && !hasGuardWithoutCar()) {
        showProblem("You need another bodyguard for another vehicle.");
        return;
    }
    const Vehicle vehicle = findParkedCar(nearest, isFreeForConvoy);
    if (!vehicle) {
        showProblem("There is no empty vehicle nearby.");
        return;
    }
    if (old) {
        old->giveUp();
    }
    cars.add(ConvoyCar(vehicle, true));
    isOn = true;
    showHelp("Your bodyguards take this vehicle when you drive.");
}

void think(const Player &player, const Vehicle &vehicle) {
    clean(vehicle);
    if (!isOn) {
        return;
    }
    if (!vehicle) {
        for (ConvoyCar &car : cars) {
            car.stopNear(player);
        }
        return;
    }
    eachGuard(giveSeat);
    for (int32_t i = 0; i < cars.size(); i++) {
        cars[i].follow(vehicle, i);
    }
}

void frame() {
    constexpr uint32_t trailFrames = 5;
    constexpr uint32_t thinkFrames = 30;
    constexpr float onGround = 3.0F; /* metres */
    if (!isOn && cars.isEmpty()) {
        return;
    }
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    if (vehicle && frameNumber() % trailFrames == 0 && vehicle.height() < onGround) {
        trail.follow({.position = vehicle.position(), .forward = vehicle.forward()});
    }
    if (frameNumber() % thinkFrames == 0) {
        think(player, vehicle);
    }
}

void reset() {
    cars.clear();
    trail.forget();
    isWaiting = false;
}

constexpr IntRange ridersRange = {.min = 1, .max = mostRiders, .step = 1, .initial = 2};
constexpr IntRange spacingRange = {.min = 5, .max = 40, .step = 5, .initial = 10};

constexpr Setting settings[] = {
    {"convoy", isOn, false},
    {"convoy_model", model, modelNames, 0},
    {"convoy_riders", ridersPerCar, ridersRange},
    {"convoy_spacing", spacing, spacingRange},
    {"convoy_catch_up", catchesUp, true},
};

constexpr auto convoyNeeds =
    listOf<vehicleNeeds, Person::enterNeeds, Person::followNeeds, Entity::removeNeeds, Vehicle::seatNeeds,
           natives::entitySetPosition, menu::natives::pedSeat, menu::natives::pedEnterVehicle,
           menu::natives::pedLeaveVehicle, menu::natives::pedFollowVehicle, menu::natives::pedDriverSkill>;

constexpr Item convoyItems[] = {
    Toggle("Follow me in their own vehicles", isOn)
        .onChange(change)
        .needs(needs<convoyNeeds>)
        .about("Your bodyguards drive behind you, and get out when you do"),
    Choice("What they drive", model, modelNames).partOf(isOn).about("The menu brings these for them"),
    Action("Take the nearest empty vehicle", addNearestCar)
        .partOf(isOn)
        .needs(needs<convoyNeeds, nearbyNeeds, Entity::moveNeeds>)
        .about("They use one from the street instead of a new one"),
    Number("Guards in each vehicle", ridersPerCar, ridersRange)
        .partOf(isOn)
        .about("How many sit in one, with the driver"),
    Number("Space between vehicles", spacing, spacingRange, " m").partOf(isOn).about("How far apart they drive"),
    Toggle("Catch up when they fall behind", catchesUp)
        .partOf(isOn)
        .about("Puts them on the road behind you when they are lost"),
    Submenu("Choose from my garage", garagePage)
        .partOf(isOn)
        .shows(writeGarageSlot)
        .about("For From my garage: which of your saved vehicles they drive"),
};

} // namespace

bool isDrivingInConvoy(const Person &guard) {
    const ConvoyCar *const car = carOf(guard);
    return car && car->isUsed() && car->isDriver(guard);
}

bool isInConvoy(const Person &guard) {
    const ConvoyCar *const car = carOf(guard);
    return car && car->isUsed();
}

const Feature convoyFeature = {.settings = settings, .init = reset, .frame = frame};

const Rows convoyRows = convoyItems;
