#include "bodyguard/bodyguard.hpp"

#include "bodyguard/convoy_models.hpp"
#include "bodyguard/convoy_places.hpp"
#include "bodyguard/follow_order.hpp"
#include "bodyguard/parked_car.hpp"
#include "common/new_vehicle.hpp"
#include "ol/angle.hpp"
#include "vehicle/garage.hpp"

using namespace ol;

namespace {

constexpr int32_t mostCars = 8;
constexpr int32_t mostRiders = 4;

constexpr float larger(float a, float b) {
    return a > b ? a : b;
}

bool isOn;
bool catchesUp;
int32_t amount; /* of cars */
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

/* Someone in a boat or on a train is like someone on foot: nobody can drive after them. */
bool canBeFollowed(const Vehicle &vehicle) {
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    return vehicle && (!info || (info->kind != VehicleKind::Boat && info->kind != VehicleKind::Train));
}

/* Neither in an aircraft nor in the middle of a jump, so that cars can appear on the ground behind it. */
bool isOnGround(const Vehicle &vehicle) {
    constexpr float highest = 3.0F; /* metres */
    const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    const bool isAircraft = info && (info->kind == VehicleKind::Helicopter || info->kind == VehicleKind::Plane);
    return !isAircraft && vehicle.height() < highest;
}

/* What the player drives, and one pass over the cars that follow it. */
struct Chase {
    Vehicle target;
    bool isOnGround = false;
    bool hasMovedOne = false; /* one car in each pass, as the next one must not land on it */
};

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

    [[nodiscard]] bool has(const Person &guard) const { return hasWithin(guard, mostRiders); }

    /* Returns false when there is no seat for them. */
    bool add(const Person &guard, int32_t mostSeats);

    /* Whether they sit in one of the first seats. */
    [[nodiscard]] bool hasWithin(const Person &guard, int32_t mostSeats) const {
        for (int32_t i = 0; i < mostSeats && i < mostRiders; i++) {
            if (riders_[i] == guard) {
                return true;
            }
        }
        return false;
    }

    /* For who changes to another car. */
    void forget(const Person &guard) {
        for (Person &rider : riders_) {
            if (rider == guard) {
                rider = {};
            }
        }
    }

    /* The dead stay in their seats, so a car without its driver is given up. */
    void forgetLost();

    /* Drives that many metres behind the player, or gets everybody into the car first. */
    void follow(Chase &chase, float distance);

    /* Lets everybody out once they have come up to the player, who is on foot. */
    void stopNear(const Player &player, float distance);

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

    [[nodiscard]] bool isInSeat(const Person &person, int32_t rider) const {
        return person.vehicle() == vehicle_ && menu::natives::pedSeat.call<int32_t>(person) == seatOf(rider);
    }

    [[nodiscard]] bool isSeated(int32_t rider) const { return isInSeat(riders_[rider], rider); }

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
    void drive(const Vehicle &target, float distance);
    void catchUp(Chase &chase, float distance);
    [[nodiscard]] bool needsOrder(const Vehicle &target, float distance);
    [[nodiscard]] bool isStuck(const Vehicle &target, float distance);

    Vehicle vehicle_;
    bool isBorrowed_ = false;
    Person riders_[mostRiders]; /* empty for a free seat */
    Step step_ = Step::Parked;
    uint32_t since_ = 0;
    Vehicle target_; /* of the last order */
    int32_t distance_ = 0;
    uint32_t orderedAt_ = 0;
    uint32_t workedAt_ = 0; /* the driver drove, or had no reason to */
    uint32_t movedAt_ = 0;
    uint32_t droveAt_ = 0; /* or was near enough */
    int32_t failedMoves_ = 0;
};

bool ConvoyCar::add(const Person &guard, int32_t mostSeats) {
    if (step_ == Step::GivenUp) {
        return false;
    }
    const int32_t seatCount = vehicle_.insideSeatCount();
    for (int32_t i = 0; i < mostSeats && i < seatCount; i++) {
        if (!riders_[i] && (isInSeat(guard, i) || vehicle_.isSeatFree(seatOf(i)))) {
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

/* Who is far away or takes too long gets there at once, unless somebody else sits there by then. */
void ConvoyCar::board() {
    constexpr uint32_t patience = 240; /* frames */
    constexpr float near = 20.0F;      /* metres */
    const bool isLate = frameNumber() - since_ > patience;
    droveAt_ = frameNumber(); /* nobody expects it to move yet */
    for (int32_t i = 0; i < mostRiders; i++) {
        Person &rider = riders_[i];
        if (!rider || isSeated(i)) {
            continue;
        }
        if (isLate && !vehicle_.isSeatFree(seatOf(i))) {
            rider = {};
        } else if (isLate || rider.distanceTo(vehicle_) > near) {
            rider.enter(vehicle_, seatOf(i));
        }
    }
}

/* An order that is no longer obeyed is given again, and so is one that the driver has but does nothing about. */
bool ConvoyCar::needsOrder(const Vehicle &target, float distance) {
    constexpr uint32_t patience = 60; /* frames */
    constexpr uint32_t longestRest = 120;
    constexpr float tooFar = 25.0F; /* metres */
    constexpr float slow = 1.0F;
    if (vehicle_.speed() > slow || vehicle_.distanceTo(target) < distance + tooFar) {
        workedAt_ = frameNumber();
    }
    if (frameNumber() - orderedAt_ < patience) {
        return false;
    }
    const bool rests = frameNumber() - workedAt_ > longestRest && frameNumber() - orderedAt_ > longestRest;
    return rests || !followOrder::isObeyed(riders_[0], vehicle_);
}

void ConvoyCar::drive(const Vehicle &target, float distance) {
    const auto metres = static_cast<int32_t>(distance);
    const bool isNew = step_ != Step::Driving || target != target_ || metres != distance_;
    if (!isNew && !needsOrder(target, distance)) {
        return;
    }
    if (isNew) {
        droveAt_ = frameNumber();
        workedAt_ = frameNumber();
    }
    step_ = Step::Driving;
    target_ = target;
    distance_ = metres;
    orderedAt_ = frameNumber();
    followOrder::give(riders_[0], vehicle_, target, metres);
}

/* Behind a wall, for example. */
bool ConvoyCar::isStuck(const Vehicle &target, float distance) {
    constexpr float nearest = 50.0F; /* metres */
    constexpr float queue = 20.0F;
    constexpr float slow = 1.0F;
    constexpr uint32_t patience = 300;
    const bool isNear = vehicle_.distanceTo(target) < larger(nearest, distance + queue);
    if (isNear) {
        failedMoves_ = 0;
    }
    if (isNear || vehicle_.speed() > slow) {
        droveAt_ = frameNumber();
    }
    return frameNumber() - droveAt_ > patience;
}

/* Puts it on the road behind the player when nobody looks. One that is broken gets nowhere from there either, so it is
 * given up after a few times. */
void ConvoyCar::catchUp(Chase &chase, float distance) {
    constexpr float lost = 150.0F; /* metres */
    constexpr float late = 70.0F;
    constexpr float nearest = 40.0F;
    constexpr uint32_t framesBetween = 300;
    constexpr int32_t mostMoves = 3;
    constexpr float fastest = 20.0F; /* metres per second */
    const Vehicle &target = chase.target;
    const bool stuck = isStuck(target, distance);
    const bool isLost = stuck || vehicle_.distanceTo(target) > larger(lost, distance + late);
    if (!catchesUp || !isLost || !chase.isOnGround || chase.hasMovedOne || frameNumber() - movedAt_ < framesBetween) {
        return;
    }
    if (stuck && failedMoves_ >= mostMoves) {
        giveUp();
        return;
    }
    const auto model = static_cast<VehicleModel>(vehicle_.model());
    const Trail::Point *const point = convoyPlaces::onRoad(trail, target.position(), larger(nearest, distance), model);
    if (!point || convoyPlaces::isInView(point->position) || convoyPlaces::isInView(vehicle_.position())) {
        return;
    }
    put(vehicle_, *point);
    vehicle_.setVelocity(point->forward * clamp(target.speed(), 0.0F, fastest));
    chase.hasMovedOne = true;
    failedMoves_ += stuck ? 1 : 0;
    movedAt_ = frameNumber();
    target_ = {}; /* the order has to be given again */
}

void ConvoyCar::follow(Chase &chase, float distance) {
    if (step_ == Step::GivenUp || !riders_[0]) {
        return;
    }
    if (!isAboard() && !areGuardsFighting()) {
        if (step_ != Step::Boarding) {
            startBoarding();
        }
        board();
    } else if (isSeated(0)) {
        catchUp(chase, distance);
        if (step_ != Step::GivenUp) {
            drive(chase.target, distance);
        }
    }
}

void ConvoyCar::stopNear(const Player &player, float distance) {
    constexpr float nearest = 30.0F; /* metres */
    constexpr float queue = 15.0F;
    constexpr float slow = 4.0F;
    const bool hasArrived = vehicle_.distanceTo(player) < larger(nearest, distance + queue) && vehicle_.speed() < slow;
    if (step_ == Step::Boarding || (step_ == Step::Driving && hasArrived)) {
        letOut();
    }
}

constexpr int32_t mostGivenUp = 2;
FixedList<ConvoyCar, mostCars + mostGivenUp> cars;
bool isWaiting; /* for a new car */
bool isShort;   /* the game did not make another one */
int32_t failures;

/* Those whose car is still to come. The game would have them run after the player and take the seats next to them. */
constexpr int32_t mostWaiting = 50;
FixedList<Person, mostWaiting> waiting;

/* What the car that loads will wear. */
VehiclePart newParts[mostWornParts];
int32_t newPartCount;
plate::Text newPlate;

ConvoyCar *carOf(const Person &guard) {
    for (ConvoyCar &car : cars) {
        if (car.has(guard)) {
            return &car;
        }
    }
    return nullptr;
}

void noLongerWaits(const Person &guard) {
    for (int32_t i = waiting.size() - 1; i >= 0; i--) {
        if (waiting[i] == guard) {
            waiting.remove(i);
        }
    }
}

/* They follow the player again. */
void endWaiting() {
    for (const Person &guard : waiting) {
        if (guard && !carOf(guard)) {
            callGuard(guard);
        }
    }
    waiting.clear();
}

/* --- New cars -------------------------------------------------------------------------------- */

void giveUpAll() {
    for (ConvoyCar &car : cars) {
        if (!car.isGivenUp()) {
            car.giveUp();
        }
    }
}

int32_t activeCars() {
    int32_t active = 0;
    for (const ConvoyCar &car : cars) {
        active += car.isGivenUp() ? 0 : 1;
    }
    return active;
}

void failed() {
    constexpr int32_t mostTries = 3; /* with other models */
    failures++;
    if (convoyModels::areSeveral() && failures < mostTries) {
        return;
    }
    failures = 0;
    if (activeCars() > 0) {
        isShort = true;
        showProblem("Another vehicle did not load. Your bodyguards share the ones they have.");
        return;
    }
    isOn = false;
    giveUpAll();
    endWaiting();
    showProblem("The vehicle for your bodyguards did not load. Try another one.");
}

void appeared(const Vehicle &vehicle, VehicleResult /*result*/) {
    isWaiting = false;
    if (isOn && !vehicle) {
        failed();
        return;
    }
    if (!isOn || !cars.add(ConvoyCar(vehicle, false))) {
        vehicle.remove();
        return;
    }
    failures = 0;
    plate::writeWhenReady(vehicle, newPlate);
    if (newPartCount > 0) {
        const Task dressing = onceFinished([vehicle] {
            isWaiting = false;
            if (vehicle) {
                vehicle.wear({newParts, newPartCount});
            }
        });
        isWaiting = static_cast<bool>(dressing); /* the next car needs the same room */
    }
}

/* The last one in the line, or the player's own while there is none. */
Vehicle endOfLine(const Vehicle &ofPlayer) {
    constexpr float farthest = 120.0F; /* metres */
    for (int32_t i = cars.size() - 1; i >= 0; i--) {
        if (!cars[i].isGivenUp() && cars[i].vehicle().distanceTo(ofPlayer) < farthest) {
            return cars[i].vehicle();
        }
    }
    return ofPlayer;
}

/* Behind the others on the road, or else next to the last one. Returns false when there is no room yet. */
bool findPlace(const Vehicle &ofPlayer, VehicleModel wanted, Trail::Point &place) {
    constexpr float roomForEach = 12.0F; /* metres */
    const float distance = (roomForEach * static_cast<float>(activeCars() + 1)) + convoyPlaces::extraLength(wanted) +
                           convoyPlaces::extraLength(static_cast<VehicleModel>(ofPlayer.model()));
    if (const Trail::Point *const point = convoyPlaces::onRoad(trail, ofPlayer.position(), distance, wanted)) {
        place = *point;
        return true;
    }
    return convoyPlaces::near(endOfLine(ofPlayer), wanted, place);
}

bool isInUse(VehicleModel wanted) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ConvoyCar &car : cars) {
        if (static_cast<VehicleModel>(car.vehicle().model()) == wanted) {
            return true;
        }
    }
    return false;
}

void requestCar(const Vehicle &ofPlayer) {
    const convoyModels::Pick next = convoyModels::pick(ofPlayer, activeCars() + failures, isInUse);
    Trail::Point place;
    if (!findPlace(ofPlayer, next.model, place)) {
        return;
    }
    newPartCount = 0;
    for (const VehiclePart &part : next.parts) {
        newParts[newPartCount++] = part;
    }
    newPlate = next.plateText;
    isWaiting = requestVehicle({.model = next.model, .position = place.position, .forward = place.forward}, appeared);
}

/* --- Everybody ------------------------------------------------------------------------------- */

int32_t seatsInUse; /* in each car, while the guards get theirs */
bool needsCar;

/* Once the player is far away, they ride with the others until then. */
void letWait(const Person &guard) {
    constexpr float leftBehind = 40.0F; /* metres */
    const Player player = Player::current();
    if (!guard.isAlive() || guard.vehicle() == player.vehicle()) {
        return;
    }
    if (carOf(guard)) {
        noLongerWaits(guard);
        return;
    }
    if (guard.distanceTo(player) > leftBehind) {
        for (ConvoyCar &car : cars) {
            if (car.add(guard, mostRiders)) {
                return;
            }
        }
    }
    if (!waiting.has(guard) && waiting.add(guard)) {
        guard.stopFollowing();
    }
}

/* As many as chosen, or more when there are not enough cars. */
int32_t seatsNeeded() {
    const int32_t most = isShort ? clamp(activeCars(), 1, amount) : amount;
    const int32_t least = (guardCount() + most - 1) / most;
    return least > ridersPerCar ? least : ridersPerCar;
}

/* Who has none, or sits in one that is fuller than it has to be. */
void giveSeat(const Person &guard) {
    ConvoyCar *const own = carOf(guard);
    if (!guard.isAlive() || guard.vehicle() == Player::current().vehicle() ||
        (own && own->hasWithin(guard, seatsInUse))) {
        return;
    }
    for (ConvoyCar &car : cars) {
        if (!car.has(guard) && car.add(guard, seatsInUse)) {
            if (own) {
                own->forget(guard);
            }
            return;
        }
    }
    needsCar = true;
}

void giveSeats(const Chase &chase) {
    seatsInUse = seatsNeeded();
    needsCar = false;
    eachGuard(giveSeat);
    const bool canComeMore = !isShort && activeCars() < amount;
    if (needsCar && canComeMore && !isWaiting && !cars.isFull() && chase.isOnGround) {
        requestCar(chase.target);
    }
    if (needsCar && canComeMore) {
        eachGuard(letWait);
    } else {
        endWaiting();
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
        } else if (!car.isDone()) {
            continue;
        } else if (!car.isBorrowed()) {
            car.vehicle().remove();
        }
        cars.remove(i);
        isShort = false; /* there may be room for another one now */
    }
}

/* After the player chose fewer, the last ones leave. */
void releaseSurplus() {
    int32_t surplus = activeCars() - amount;
    for (int32_t i = cars.size() - 1; i >= 0 && surplus > 0; i--) {
        if (!cars[i].isGivenUp()) {
            cars[i].giveUp();
            surplus--;
        }
    }
}

void tryAgain() {
    isShort = false;
    failures = 0;
}

void change() {
    trail.forget();
    tryAgain();
    if (!isOn) {
        giveUpAll();
        endWaiting();
    } else if (guardCount() == 0) {
        showHelp("Now get bodyguards: they drive the vehicles.");
    }
}

void fillCars() {
    const int32_t missing = bringGuards(amount * ridersPerCar);
    if (missing == 0) {
        showProblem("You have enough bodyguards for these vehicles.");
        return;
    }
    showHelp({missing == 1 ? "{1} bodyguard is coming." : "{1} bodyguards are coming.", missing});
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
    if (cars.isFull() || (!old && activeCars() >= amount)) {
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

/* How far behind the player each one drives. The end of a long line would get lost, so it has smaller gaps. */
class Line {
  public:
    explicit Line(const Vehicle &ofPlayer) : distance_(convoyPlaces::extraLength(modelOfCar(ofPlayer))) {}

    /* For the next car in it. */
    float next(const ConvoyCar &car) {
        constexpr int32_t longest = 160; /* metres, without what trucks add */
        const int32_t gap = spacing * amount > longest ? longest / amount : spacing;
        distance_ += static_cast<float>(gap) + convoyPlaces::extraLength(modelOfCar(car.vehicle()));
        return distance_;
    }

  private:
    static VehicleModel modelOfCar(const Vehicle &car) { return static_cast<VehicleModel>(car.model()); }

    float distance_;
};

void think(const Player &player, const Vehicle &vehicle) {
    clean(vehicle);
    if (!isOn) {
        return;
    }
    releaseSurplus();
    Line line(vehicle);
    if (!canBeFollowed(vehicle)) {
        endWaiting();
        for (ConvoyCar &car : cars) {
            if (!car.isGivenUp()) {
                car.stopNear(player, line.next(car));
            }
        }
        return;
    }
    Chase chase = {.target = vehicle, .isOnGround = isOnGround(vehicle)};
    giveSeats(chase);
    for (ConvoyCar &car : cars) {
        if (!car.isGivenUp()) {
            car.follow(chase, line.next(car));
        }
    }
}

void frame() {
    constexpr uint32_t trailFrames = 5;
    constexpr uint32_t thinkFrames = 30;
    if (!isOn && cars.isEmpty()) {
        return;
    }
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    if (vehicle && frameNumber() % trailFrames == 0 && canBeFollowed(vehicle) && isOnGround(vehicle)) {
        trail.follow({.position = vehicle.position(), .forward = vehicle.forward()});
    }
    if (frameNumber() % thinkFrames == 0) {
        think(player, vehicle);
    }
}

void reset() {
    cars.clear();
    waiting.clear();
    trail.forget();
    isWaiting = false;
    tryAgain();
}

/* Takes away its vehicles, but not those from the street. */
bool stop() {
    isOn = false;
    giveUpAll();
    endWaiting();
    clean(Player::current().vehicle());
    return cars.isEmpty() && !isWaiting;
}

constexpr IntRange amountRange = {.min = 1, .max = mostCars, .step = 1, .initial = 4};
constexpr IntRange ridersRange = {.min = 1, .max = mostRiders, .step = 1, .initial = 2};
constexpr IntRange spacingRange = {.min = 5, .max = 40, .step = 5, .initial = 10};

constexpr Setting settings[] = {
    {"convoy", isOn, false},
    {"convoy_amount", amount, amountRange},
    {"convoy_riders", ridersPerCar, ridersRange},
    {"convoy_spacing", spacing, spacingRange},
    {"convoy_catch_up", catchesUp, true},
};

constexpr auto convoyNeeds =
    listOf<vehicleNeeds, Person::enterNeeds, Person::followNeeds, Entity::removeNeeds, Entity::velocityNeeds,
           Vehicle::seatNeeds, natives::entitySetPosition, menu::natives::pedSeat, menu::natives::pedEnterVehicle,
           menu::natives::pedLeaveVehicle, followOrder::needs>;

constexpr Item convoyItems[] = {
    Toggle("Follow me in their own vehicles", isOn)
        .onChange(change)
        .needs(needs<convoyNeeds>)
        .about("Your bodyguards drive behind you, and get out when you do"),
    Number("How many vehicles", amount, amountRange)
        .foundBy("cars")
        .partOf(isOn)
        .onChange(tryAgain)
        .about("At most; each one needs a bodyguard who drives it"),
    Submenu("What they drive", convoyModels::page)
        .foundBy("cars")
        .partOf(isOn)
        .shows(convoyModels::write)
        .about("The menu brings these vehicles for them"),
    Submenu("Which saved vehicles", garagePage)
        .partOf([] { return isOn && convoyModels::areSaved(); })
        .shows(writeGarageSlot)
        .about("The ones of yours that they drive"),
    Action("Take the nearest empty vehicle", addNearestCar)
        .partOf(isOn)
        .needs(needs<convoyNeeds, nearbyNeeds, Entity::moveNeeds>)
        .about("They use one from the street instead of a new one"),
    Number("Guards in each vehicle", ridersPerCar, ridersRange)
        .partOf(isOn)
        .about("How many sit in one, with the driver"),
    Action("Get enough bodyguards", fillCars)
        .foundBy("spawn")
        .partOf(isOn)
        .needs(needs<newGuardNeeds>)
        .about("As many come as are missing to fill these vehicles"),
    Number("Space between vehicles", spacing, spacingRange, " m")
        .partOf(isOn)
        .about("How far apart they drive; less when many of them would make too long a line"),
    Toggle("Catch up when they fall behind", catchesUp)
        .partOf(isOn)
        .about("Puts them on the road behind you when they are lost"),
};

} // namespace

bool isDrivingInConvoy(const Person &guard) {
    const ConvoyCar *const car = carOf(guard);
    return car && car->isUsed() && car->isDriver(guard);
}

bool isInConvoy(const Person &guard) {
    const ConvoyCar *const car = carOf(guard);
    return car ? car->isUsed() : waiting.has(guard);
}

/* The guards take the new ones as soon as they are out. */
void renewConvoy() {
    tryAgain();
    for (ConvoyCar &car : cars) {
        if (!car.isGivenUp() && !car.isBorrowed()) {
            car.giveUp();
        }
    }
}

const Feature convoyFeature = {.settings = settings, .init = reset, .frame = frame, .stop = stop};

const Rows convoyRows = convoyItems;
