#include "bodyguard/bodyguard.hpp"

#include "common/fight.hpp"
#include "common/people.hpp"
#include "teleport/teleport.hpp"

using namespace ol;

namespace {

namespace trip {

constexpr int32_t toWaypoint = 0;
constexpr const char *names[] = {"To my waypoint", "Around", nullptr};

} // namespace trip

struct Style {
    float speed; /* metres per second */
    int32_t rules;
};

constexpr int32_t careful = 0x104083;
constexpr int32_t careless = 0x10003c; /* goes around others, and does not wait at lights */
constexpr Style styles[] = {
    {.speed = 14.0F, .rules = careful},
    {.speed = 25.0F, .rules = careful},
    {.speed = 40.0F, .rules = careless},
};
constexpr const char *styleNames[] = {"Calm", "Fast", "Reckless", nullptr};
static_assert(count(styleNames) == count(styles) + 1, "one name for each style");

constexpr const char *seatNames[] = {"In front", "In the back", nullptr};

int32_t destinationKind;
int32_t style;
int32_t seat;

/* A free one besides the driver's, or the driver's when there is none. */
int32_t freeSeat(const Vehicle &vehicle) {
    const int32_t first = seats::passenger + seat;
    const int32_t seatCount = vehicle.insideSeatCount() + seats::driver;
    for (int32_t i = first; i < seatCount; i++) {
        if (vehicle.isSeatFree(i)) {
            return i;
        }
    }
    return vehicle.isSeatFree(seats::passenger) ? seats::passenger : seats::driver;
}

class Chauffeur {
  public:
    void call();
    void appear(const Person &person);
    void sendAway();
    void update();

    /* Starts the trip again, as after a change of the options. */
    void plan() {
        isOrdered_ = false;
        hasArrived_ = false;
    }

    void forget() { *this = {}; }

    /* Returns whether the player has the wheel again. */
    bool stop() {
        if (step_ == Step::Swapping || step_ == Step::Driving) {
            sendAway();
        }
        return step_ == Step::None;
    }

  private:
    enum class Step : uint8_t {
        None,
        Coming,
        Swapping, /* the player moves to another seat */
        Driving,
        Leaving, /* the player takes the wheel */
    };

    void goTo(Step step) {
        step_ = step;
        since_ = frameNumber();
    }

    [[nodiscard]] bool isLate() const {
        constexpr uint32_t patience = 300; /* frames */
        return frameNumber() - since_ > patience;
    }

    void swap();
    void takeWheel();
    void drive();
    void driveToWaypoint();
    void order() const;
    void wait(const char *reason);

    Person driver_;
    Vehicle vehicle_;
    Vec3 destination_;
    Step step_ = Step::None;
    uint32_t since_ = 0;
    float stillSeconds_ = 0.0F;
    bool isOrdered_ = false;
    bool hasArrived_ = false;
};

Chauffeur chauffeur;

void Chauffeur::call() {
    constexpr Vec3 above = {.z = 1.0F};
    constexpr float distance = 4.0F; /* metres */
    const Player player = Player::current();
    if (step_ != Step::None) {
        showProblem("Your chauffeur is already there.");
        return;
    }
    vehicle_ = player.vehicle();
    if (!vehicle_ || freeSeat(vehicle_) == seats::driver) {
        showProblem("Get in a vehicle with a free seat first.");
        return;
    }
    const bool isAccepted = requestPerson(
        {
            .model = randomModel(peopleGroups[peopleGroup::men]),
            .position = vehicle_.position() - (vehicle_.right().horizontal() * distance) + above,
            .forward = vehicle_.forward(),
        },
        [](const Person &person) { chauffeur.appear(person); });
    if (isAccepted) {
        goTo(Step::Coming);
    }
}

void Chauffeur::appear(const Person &person) {
    const Player player = Player::current();
    if (!person || step_ != Step::Coming || player.vehicle() != vehicle_) {
        person.remove();
        forget();
        showProblem("Your chauffeur could not come. Try again.");
        return;
    }
    driver_ = person;
    setGroup(driver_, PersonGroup::Player);
    makeBrave(driver_);
    driver_.setInvincible(true);
    if (menu::natives::pedSeat.call<int32_t>(player) == seats::driver) {
        player.enter(vehicle_, freeSeat(vehicle_));
    }
    goTo(Step::Swapping);
}

void Chauffeur::swap() {
    if (driver_.vehicle() == vehicle_) {
        menu::natives::pedDriverSkill.call(driver_, 1.0F);
        vehicle_.startEngine();
        plan();
        goTo(Step::Driving);
    } else if (vehicle_.isSeatFree(seats::driver)) {
        driver_.enter(vehicle_);
    } else if (isLate()) {
        sendAway();
        showProblem("There is no room at the wheel.");
    }
}

void Chauffeur::sendAway() {
    if (step_ == Step::None) {
        showProblem("You have no chauffeur.");
        return;
    }
    vehicle_.letEngineStop();
    driver_.remove();
    goTo(Step::Leaving);
}

void Chauffeur::takeWheel() {
    const Player player = Player::current();
    const bool isPassenger =
        player.vehicle() == vehicle_ && menu::natives::pedSeat.call<int32_t>(player) != seats::driver;
    if (!vehicle_ || !isPassenger || isLate()) {
        forget();
    } else if (vehicle_.isSeatFree(seats::driver)) {
        player.enter(vehicle_);
    }
}

void Chauffeur::order() const {
    constexpr float stopDistance = 10.0F; /* metres */
    const Style &chosen = styles[style];
    if (destinationKind == trip::toWaypoint) {
        menu::natives::pedDriveTo.call(driver_, vehicle_, destination_, chosen.speed, chosen.rules, 1, stopDistance,
                                       stopDistance, 0, 0);
    } else {
        menu::natives::pedDriveAround.call(driver_, vehicle_, chosen.speed, chosen.rules, 0);
    }
}

void Chauffeur::wait(const char *reason) {
    if (isOrdered_ || !hasArrived_) {
        driver_.stop();
        showProblem(reason);
    }
    isOrdered_ = false;
    hasArrived_ = true;
}

void Chauffeur::driveToWaypoint() {
    constexpr float moved = 5.0F; /* metres */
    constexpr float arrived = 15.0F;
    constexpr float endOfRoad = 250.0F;
    constexpr float endOfRoadSeconds = 10.0F;
    constexpr float standing = 0.5F;
    Vec3 waypoint;
    if (!findWaypoint(waypoint)) {
        if (!isOrdered_) {
            wait("Set a waypoint on the map for your chauffeur.");
            return;
        }
        waypoint = destination_; /* the game takes it off the map close to the end */
    }
    if ((waypoint - destination_).horizontalLength() > moved) {
        plan();
    }
    if (hasArrived_) {
        return;
    }
    const float distance = (waypoint - vehicle_.position()).horizontalLength();
    const bool isStanding = isOrdered_ && vehicle_.speed() < standing;
    stillSeconds_ = isStanding ? stillSeconds_ + frameSeconds() : 0.0F;
    if (distance < arrived) {
        wait("You have arrived.");
    } else if (stillSeconds_ > endOfRoadSeconds && distance < endOfRoad) {
        wait("The road goes no nearer.");
    } else if (!isOrdered_) {
        destination_ = waypoint;
        destination_.z = vehicle_.position().z + 1.0F;
        order();
        isOrdered_ = true;
    }
}

void Chauffeur::drive() {
    constexpr float lost = 100.0F; /* metres */
    const Player player = Player::current();
    if (!driver_ || !vehicle_ || !driver_.isAlive() || driver_.vehicle() != vehicle_) {
        sendAway();
    } else if (player.vehicle() != vehicle_) {
        if (isOrdered_) {
            driver_.stop();
        }
        plan();
        if (player.distanceTo(vehicle_) > lost) {
            sendAway();
        }
    } else if (destinationKind == trip::toWaypoint) {
        driveToWaypoint();
    } else if (!isOrdered_) {
        order();
        isOrdered_ = true;
    }
}

void Chauffeur::update() {
    constexpr uint32_t retryFrames = 10;
    if (step_ == Step::Driving) {
        drive();
    } else if (step_ != Step::None && frameNumber() % retryFrames == 0) {
        if (step_ == Step::Swapping) {
            swap();
        } else if (step_ == Step::Leaving) {
            takeWheel();
        }
    }
}

constexpr Setting settings[] = {
    {"chauffeur_trip", destinationKind, trip::names, 0},
    {"chauffeur_style", style, styleNames, 0},
    {"chauffeur_seat", seat, seatNames, 1},
};

constexpr Item chauffeurItems[] = {
    Action("Call a chauffeur", [] { chauffeur.call(); })
        .needs(needs<personNeeds, fightNeeds, Person::enterNeeds, Vehicle::seatNeeds, Vehicle::engineNeeds,
                     Entity::removeNeeds, menu::addresses::waypoint, menu::natives::pedSeat, menu::natives::pedDriveTo,
                     menu::natives::pedDriveAround, menu::natives::pedDriverSkill>)
        .about("Takes the wheel of the vehicle you sit in and drives you"),
    Choice("Drive me", destinationKind, trip::names)
        .onChange([] { chauffeur.plan(); })
        .about("For To my waypoint, set one on the map first"),
    Choice("Driving style", style, styleNames)
        .onChange([] { chauffeur.plan(); })
        .about("Reckless goes through red lights and around others"),
    Choice("My seat", seat, seatNames).about("Where you sit while the chauffeur drives"),
    Action("Send the chauffeur away", [] { chauffeur.sendAway(); }).about("You take the wheel again"),
};

} // namespace

const Feature chauffeurFeature = {
    .settings = settings,
    .init = [] { chauffeur.forget(); },
    .frame = [] { chauffeur.update(); },
    .stop = [] { return chauffeur.stop(); },
};

const Rows chauffeurRows = chauffeurItems;
