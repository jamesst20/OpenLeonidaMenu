#include "bodyguard/bodyguard.hpp"

#include "bodyguard/trail.hpp"
#include "ol/angle.hpp"

using namespace ol;

namespace {

constexpr int32_t mostCars = 4;
constexpr int32_t mostRiders = 4;
constexpr float carLength = 12.0F; /* metres, with some room */

/* Like the player's own one for the first name. */
constexpr VehicleModel models[] = {
    VehicleModel::None,          VehicleModel::Granger,   VehicleModel::Baller,       VehicleModel::CavalcadeXL,
    VehicleModel::LandstalkerXL, VehicleModel::Buffalo19, VehicleModel::StreetBlazer,
};
constexpr const char *modelNames[] = {
    "Same as mine", "Granger", "Baller", "Cavalcade XL", "Landstalker XL", "Buffalo 19", "Street Blazer", nullptr,
};
static_assert(count(modelNames) == count(models) + 1, "one name for each model");

bool isOn;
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
    explicit ConvoyCar(const Vehicle &vehicle) : vehicle_(vehicle), since_(frameNumber()) {
        vehicle.setInvincible(true);
    }

    [[nodiscard]] const Vehicle &vehicle() const { return vehicle_; }
    [[nodiscard]] bool isDriver(const Person &guard) const { return riders_[0] == guard; }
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

    Vehicle vehicle_;
    Person riders_[mostRiders]; /* empty for a free seat */
    Step step_ = Step::Parked;
    uint32_t since_ = 0;
    Vehicle target_; /* of the last order */
    int32_t distance_ = 0;
    uint32_t movedAt_ = 0;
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
    menu::natives::pedDriverSkill.call(riders_[0], 1.0F);
    menu::natives::pedFollowVehicle.call(riders_[0], vehicle_, target, speed, style, distance, 0);
}

void ConvoyCar::catchUp(const Vehicle &target, int32_t place) {
    constexpr float lost = 150.0F; /* metres */
    constexpr float nearest = 40.0F;
    constexpr uint32_t framesBetween = 300;
    if (vehicle_.distanceTo(target) < lost || frameNumber() - movedAt_ < framesBetween) {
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

/* --- New cars -------------------------------------------------------------------------------- */

void appeared(const Vehicle &vehicle, VehicleResult /*result*/) {
    isWaiting = false;
    if (!vehicle) {
        isOn = false;
        showHelp("The car for your bodyguards did not load. Try another one.");
    } else if (!isOn || !cars.add(ConvoyCar(vehicle))) {
        vehicle.remove();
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

void requestCar(const Vehicle &target) {
    const float distance = carLength * static_cast<float>(cars.size() + 1);
    const Vec3 forward = target.forward().horizontal();
    const Trail::Point *const onRoad = trail.behind(target.position(), distance);
    const Trail::Point start =
        onRoad ? *onRoad : Trail::Point{.position = target.position() - (forward * distance), .forward = forward};
    isWaiting =
        requestVehicle({.model = modelLike(target), .position = start.position, .forward = start.forward}, appeared);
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
            car.vehicle().remove();
            cars.remove(i);
        }
    }
}

void change() {
    trail.forget();
    if (!isOn) {
        for (ConvoyCar &car : cars) {
            car.giveUp();
        }
    }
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
};

constexpr Item items[] = {
    Toggle("Follow my car in their own", isOn)
        .onChange(change)
        .needs(needs<vehicleNeeds, Person::enterNeeds, Person::followNeeds, Entity::removeNeeds, Vehicle::seatNeeds,
                     natives::entitySetPosition, menu::natives::pedSeat, menu::natives::pedEnterVehicle,
                     menu::natives::pedLeaveVehicle, menu::natives::pedFollowVehicle, menu::natives::pedDriverSkill>),
    Choice("Car", model, modelNames),
    Number("Guards per car", ridersPerCar, ridersRange),
    Number("Distance between cars (m)", spacing, spacingRange),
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

const Page convoyPage = {.title = "Convoy", .items = items};
