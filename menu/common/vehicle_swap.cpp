#include "common/vehicle_swap.hpp"

#include "common/new_vehicle.hpp"

using namespace ol;

namespace {

VehicleSwap *loading; /* whose vehicle loads, or nullptr */

/* --- Kinds of vehicles ----------------------------------------------------------------------- */

VehicleKind kindOf(VehicleModel model) {
    const VehicleInfo *const info = infoOf(model);
    return info ? info->kind : VehicleKind::Sedan;
}

VehicleKind kindOf(const Vehicle &vehicle) {
    return kindOf(static_cast<VehicleModel>(vehicle.model()));
}

bool isAircraft(VehicleKind kind) {
    return kind == VehicleKind::Helicopter || kind == VehicleKind::Plane;
}

bool hasTwoWheels(VehicleKind kind) {
    return kind == VehicleKind::Motorcycle || kind == VehicleKind::Bicycle;
}

bool isPulledOrOnRails(VehicleKind kind) {
    return kind == VehicleKind::Train || kind == VehicleKind::Trailer;
}

/* --- How it stands and moves ----------------------------------------------------------------- */

constexpr float slowestFlight = 50.0F; /* metres per second, at which every plane stays in the air */

/* Without leaning to a side. */
Vec3 levelRight(const Vec3 &forward) {
    return Vec3{.x = forward.y, .y = -forward.x}.normalized();
}

/* On its wheels, whichever way it lies or points now. */
void putLevel(VehiclePose &pose, const Vec3 &velocity) {
    constexpr float straightUp = 0.1F;
    const Vec3 front = pose.forward.horizontalLength() > straightUp ? pose.forward : velocity;
    pose.forward = front.horizontalLength() > straightUp ? front.horizontal().normalized() : Vec3{.y = 1.0F};
    pose.right = levelRight(pose.forward);
}

/* Out of sight, and in nobody's way. */
void hide(const Vehicle &vehicle) {
    vehicle.setVisible(false);
    menu::natives::entityCollision.call(vehicle, false, 0, 1);
    vehicle.setFrozen(true);
}

void show(const Vehicle &vehicle) {
    vehicle.setFrozen(false);
    menu::natives::entityCollision.call(vehicle, true, 0, 1);
    vehicle.setVisible(true);
}

void put(const Vehicle &vehicle, const VehicleSize &size, const VehiclePose &pose, bool onGround) {
    constexpr float wrongPlace = 1.0F; /* metres */
    const Vec3 position = size.positionIn(pose);
    vehicle.setPosition(position);
    vehicle.turnTo(pose.forward, pose.right);
    if (!onGround) {
        return;
    }
    vehicle.putOnGround(); /* the game knows better how far the wheels reach down */
    if (vehicle.distanceTo(position) > wrongPlace) {
        vehicle.setPosition(position);
        vehicle.turnTo(pose.forward, pose.right);
    }
}

void removeOrHide(const Vehicle &vehicle) {
    if (vehicle && !vehicle.remove()) {
        hide(vehicle);
        vehicle.letGo();
    }
}

} // namespace

/* --- The people ------------------------------------------------------------------------------ */

Riders ridersOf(const Vehicle &vehicle) {
    constexpr float reach = 15.0F; /* metres, of a long bus */
    Riders riders;
    const auto addIfInside = [&riders, &vehicle](const Person &person) {
        if (!person || person.vehicle() != vehicle) {
            return;
        }
        const Rider rider = {.person = person, .seat = menu::natives::pedSeat.call<int32_t>(person)};
        riders.insert(rider.seat == seats::driver ? 0 : riders.size(), rider);
    };
    const Player player = Player::current();
    const Vec3 place = vehicle.position();
    addIfInside(player);
    for (const uintptr_t object : EntityList(EntityKind::Person)) {
        if (object != player.object() && objectPosition(object).distanceSquared(place) < reach * reach) {
            addIfInside(Entity::of(object).asPerson());
        }
    }
    return riders;
}

Person driverOf(const Vehicle &vehicle) {
    const Riders riders = ridersOf(vehicle);
    return !riders.isEmpty() && riders[0].seat == seats::driver ? riders[0].person : Person();
}

bool canTakeOver(const Vehicle &old, VehicleModel model, bool intoTheSky) {
    const VehicleKind before = kindOf(old);
    const VehicleKind after = kindOf(model);
    if (isPulledOrOnRails(before) || isPulledOrOnRails(after)) {
        return false;
    }
    if (intoTheSky) {
        return true;
    }
    if (before == VehicleKind::Boat || after == VehicleKind::Boat) {
        return before == after;
    }
    if (isAircraft(before) && !isAircraft(after)) {
        Vec3 ground;
        return findGround(VehicleSize(old).poseOf(old).ground, old, ground);
    }
    return true;
}

/* --- From the order to the end --------------------------------------------------------------- */

bool VehicleSwap::start(const Order &order) {
    constexpr Vec3 above = {.z = 20.0F};
    if (step_ == Step::ChangingOver) {
        return false;
    }
    const VehicleRequest request = {
        .model = order.model,
        .position = order.old.position() + above,
        .forward = order.old.forward(),
        .look = order.look,
        .inTheAir = true,
    };
    if (!requestVehicle(request, loaded)) {
        return false;
    }
    cancel();
    order_ = order;
    loading = this;
    next(Step::Loading);
    return true;
}

void VehicleSwap::next(Step step) {
    step_ = step;
    since_ = pacedFrames();
}

void VehicleSwap::finish(const Vehicle &vehicle, Result result) {
    if (order_.done) {
        order_.done(order_, vehicle, result);
    }
}

void VehicleSwap::giveUp(Result result) {
    discardNew();
    next(Step::None);
    finish({}, result);
}

void VehicleSwap::cancel() {
    if (step_ == Step::ChangingOver) {
        return;
    }
    if (loading == this) {
        loading = nullptr;
    }
    if (step_ != Step::Going) {
        discardNew();
    }
    new_ = {};
    step_ = Step::None;
}

void VehicleSwap::forget() {
    if (loading == this) {
        loading = nullptr;
    }
    new_ = {};
    starting_ = {};
    step_ = Step::None;
}

void VehicleSwap::loaded(const Vehicle &vehicle, VehicleResult result) {
    VehicleSwap *const swap = loading;
    loading = nullptr;
    if (!swap) { /* it was given up meanwhile */
        vehicle.remove();
        return;
    }
    if (result != VehicleResult::Made) {
        swap->giveUp(result == VehicleResult::NotLoaded ? Result::NotLoaded : Result::Refused);
        return;
    }
    swap->new_ = vehicle;
    hide(vehicle);
    swap->next(Step::Finishing);
}

void VehicleSwap::discardNew() {
    removeOrHide(new_);
    new_ = {};
}

/* The game leaves out details of what is far away. */
void VehicleSwap::followOld() const {
    constexpr Vec3 above = {.z = 20.0F};
    new_.setPosition(order_.old.position() + above);
}

bool VehicleSwap::isStillDriven() const {
    const Person &driver = order_.driver;
    return order_.old && driver.isAlive() && driver.vehicle() == order_.old &&
           menu::natives::pedSeat.call<int32_t>(driver) == seats::driver;
}

void VehicleSwap::update() {
    constexpr uint32_t framesForParts = 10;
    constexpr uint32_t framesForRoom = 60; /* the road may get wider */
    constexpr uint32_t framesToGo = 5;
    holdUp();
    if (step_ == Step::None || step_ == Step::Loading) {
        return;
    }
    const uint32_t frames = pacedFrames() - since_;
    if (step_ == Step::ChangingOver) {
        waitForEverybody(frames);
        return;
    }
    if (step_ == Step::Going) {
        keepSpeed();
        if (frames >= framesToGo) {
            new_ = {}; /* it belongs to its driver now */
            next(Step::None);
        }
        return;
    }
    if (!new_ || !isStillDriven()) {
        giveUp(new_ ? Result::DriverLeft : Result::Failed);
        return;
    }
    followOld();
    if (step_ == Step::Finishing && frames >= framesToFinish) {
        if (order_.dress) {
            order_.dress(new_);
        }
        new_.startEngine();
        next(Step::WaitingForParts);
    } else if (step_ == Step::WaitingForParts && frames >= framesForParts) {
        next(Step::WaitingForRoom);
    } else if (step_ == Step::WaitingForRoom) {
        const Result result = tryToChange();
        const bool mayStillWork = result == Result::NoRoom || result == Result::StillFlying;
        if (result != Result::Done && (!mayStillWork || frames >= framesForRoom)) {
            giveUp(result);
        }
    }
}

/* --- What will happen ------------------------------------------------------------------------ */

VehicleSwap::Motion VehicleSwap::motionOfOld() const {
    constexpr float upright = 0.5F; /* how much the roof points up */
    const Vehicle &old = order_.old;
    const VehicleSize size(old);
    Motion motion = {.pose = size.poseOf(old), .size = size, .velocity = old.velocity(), .spin = old.spin()};
    if (kindOf(old) == VehicleKind::Boat) {
        return motion;
    }
    if (motion.pose.up().z > upright) {
        motion.isOnGround = findGround(motion.pose.ground, old, motion.pose.ground);
    } else if (findGround(old.position(), old, motion.pose.ground)) { /* it slides on its side or roof */
        motion.isOnGround = true;
        motion.spin = {};
        putLevel(motion.pose, motion.velocity);
    }
    return motion;
}

/* Everybody keeps the seat if the new one has it. */
bool VehicleSwap::planSeats() {
    const Riders riders = ridersOf(order_.old);
    const int32_t seatCount = new_.insideSeatCount();
    const auto isSeatTaken = [this](int32_t seat) {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const Change &change : changes_) {
            if (change.seat == seat) {
                return true;
            }
        }
        return false;
    };
    changes_.clear();
    for (const Rider &rider : riders) {
        const bool hasSame = rider.seat >= seats::driver && rider.seat - seats::driver < seatCount;
        changes_.add({.rider = rider, .seat = hasSame ? rider.seat : noSeat});
    }
    leavesOld_ = order_.leavesOldOne;
    for (Change &change : changes_) {
        for (int32_t i = 1; i < seatCount && change.seat == noSeat; i++) {
            if (const int32_t seat = seats::driver + i; !isSeatTaken(seat)) {
                change.seat = seat;
            }
        }
        leavesOld_ = leavesOld_ || (change.seat == noSeat && !change.rider.person.isStreetLife());
    }
    return isSeatTaken(seats::driver);
}

/* High above, for an aircraft that starts there. */
bool VehicleSwap::planSky() {
    constexpr float heights[] = {100.0F, 160.0F, 220.0F}; /* metres, over higher and higher houses */
    const float speed = before_.velocity.horizontalLength();
    putLevel(after_.pose, before_.velocity);
    after_.velocity = after_.pose.forward * (speed > slowestFlight ? speed : slowestFlight);
    after_.spin = {};
    after_.isOnGround = false;
    const VehiclePose start = after_.pose;
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const float height : heights) {
        after_.pose = start.movedBy({.z = height});
        if (hasRoom(after_.pose, after_.size, order_.old)) {
            return true;
        }
    }
    return false;
}

bool VehicleSwap::planPlace() {
    const Vehicle &old = order_.old;
    const VehicleKind kind = kindOf(order_.model);
    after_ = before_;
    after_.size = VehicleSize(new_);
    if (order_.intoTheSky) {
        return planSky();
    }
    VehiclePose &pose = after_.pose;
    if (before_.isOnGround && (hasTwoWheels(kind) || hasTwoWheels(kindOf(old)))) {
        pose.right = levelRight(pose.forward); /* it leans in curves */
    }
    if (kind == VehicleKind::Boat) { /* the middle of every boat is about as high above the water */
        pose.ground.z += old.position().z - after_.size.positionIn(pose).z;
    }
    if (kind == VehicleKind::Plane && !before_.isOnGround && before_.velocity.length() < slowestFlight) {
        after_.velocity = pose.forward * slowestFlight;
    }
    return findRoomInPlaceOf(old, before_.size, after_.size, before_.isOnGround, pose);
}

/* Before anything moves, as the old one would be in its own way later. */
bool VehicleSwap::planBehind() {
    VehiclePose ahead = order_.intoTheSky ? before_.pose : after_.pose;
    ahead.ground.z = before_.pose.ground.z;
    return findRoomBehind(order_.old, ahead, after_.size, before_.size, before_.isOnGround, behind_);
}

/* --- The change ------------------------------------------------------------------------------ */

VehicleSwap::Result VehicleSwap::tryToChange() {
    before_ = motionOfOld();
    if (!before_.size || !VehicleSize(new_) || !planSeats()) {
        return Result::Refused;
    }
    if (leavesOld_ && !before_.isOnGround && kindOf(order_.old) != VehicleKind::Boat) {
        return order_.leavesOldOne ? Result::StillFlying : Result::NoSeats;
    }
    if (!planPlace()) {
        return Result::NoRoom;
    }
    if (const bool hasRoomBehind = planBehind(); leavesOld_ && !hasRoomBehind) {
        return Result::NoRoom;
    }
    changeOver();
    return Result::Done;
}

void VehicleSwap::changeOver() {
    menu::natives::entityCollision.call(order_.old, false, 0, 1);
    order_.old.setFrozen(true);
    show(new_);
    put(new_, after_.size, after_.pose, after_.isOnGround);
    new_.setVelocity(after_.velocity);
    new_.setSpin(after_.spin);
    for (const Change &change : changes_) {
        if (change.seat != noSeat) {
            change.rider.person.enter(new_, change.seat);
        }
    }
    next(Step::ChangingOver);
    waitForEverybody(0); /* mostly they are there at once */
}

void VehicleSwap::waitForEverybody(uint32_t frames) {
    constexpr uint32_t patience = 15;
    bool isEverybodyIn = true;
    for (const Change &change : changes_) {
        isEverybodyIn = isEverybodyIn && (change.seat == noSeat || isIn(change));
    }
    if (isEverybodyIn) {
        finishChange();
    } else if (frames >= patience) {
        if (isIn(changes_[0])) { /* the driver */
            finishChange();
        } else {
            undo();
        }
    } else {
        keepSpeed();
    }
}

void VehicleSwap::finishChange() {
    for (const Change &change : changes_) {
        if (isIn(change)) {
            continue;
        }
        if (change.rider.person.isStreetLife()) {
            change.rider.person.remove();
        } else {
            leavesOld_ = true;
        }
    }
    if (leavesOld_) {
        leaveOldBehind();
    } else {
        removeOrHide(order_.old);
    }
    keepSpeed();
    new_.letEngineStop(); /* with the driver, as usual */
    if (kindOf(order_.model) == VehicleKind::Helicopter && !after_.isOnGround) {
        starting_ = new_;
        startedAt_ = pacedFrames();
    }
    next(Step::Going);
    finish(new_, Result::Done);
}

/* As if nothing had happened. */
void VehicleSwap::undo() {
    for (const Change &change : changes_) {
        if (isIn(change)) {
            change.rider.person.enter(order_.old, change.rider.seat);
        }
    }
    show(order_.old);
    order_.old.setVelocity(before_.velocity);
    order_.old.setSpin(before_.spin);
    giveUp(Result::Failed);
}

void VehicleSwap::leaveOldBehind() const {
    const Vehicle &old = order_.old;
    show(old);
    put(old, before_.size, behind_, before_.isOnGround);
    old.setVelocity({});
    old.setSpin(Vec3{});
}

/* The wheels may brake it while they find the ground. */
void VehicleSwap::keepSpeed() const {
    constexpr float slower = 0.8F;
    if (new_.speed() < after_.velocity.length() * slower) {
        new_.setVelocity(after_.velocity);
    }
}

/* The blades of a helicopter need some seconds before they carry it, so it does not sink until then. */
void VehicleSwap::holdUp() {
    constexpr uint32_t framesToLift = 225;
    if (!starting_) {
        return;
    }
    if (pacedFrames() - startedAt_ > framesToLift) {
        starting_ = {};
        return;
    }
    Vec3 velocity = starting_.velocity();
    if (velocity.z < 0.0F) {
        velocity.z = 0.0F;
        starting_.setVelocity(velocity);
    }
}

const char *reasonOf(VehicleSwap::Result result) {
    using enum VehicleSwap::Result;
    switch (result) {
    case Done:
        return nullptr;
    case NotLoaded:
        return "The vehicle did not load. Try again.";
    case Refused:
        return "The game did not accept this vehicle.";
    case NoRoom:
        return "There is no room for it here. Try again where there is more.";
    case NoSeats:
        return "It has too few seats for everybody.";
    case StillFlying:
        return "Your old vehicle stays behind, so land it first.";
    case DriverLeft:
        return "Nobody drives the old vehicle any more.";
    default:
        return "The change did not work. Try again.";
    }
}
