#include "bodyguard/bodyguard.hpp"

#include "self/self.hpp"

#include "bodyguard/lookalike.hpp"
#include "common/fight.hpp"
#include "common/people.hpp"
#include "common/spawned.hpp"

using namespace ol;

namespace {

/* --- Clones ---------------------------------------------------------------------------------- */

enum class Role : int32_t { Friend, Enemy, Bystander };
constexpr const char *roleNames[] = {"Friend", "Enemy", "Just stands there", nullptr};

int32_t role;
Spawned<Person, 8> clones;
Lookalike lookalike;

void cloneAppeared(const Person &clone) {
    if (!clone) {
        showProblem("Your clone did not load. Try again.");
        return;
    }
    clones.add(clone);
    dressLikePlayer(clone);
    switch (static_cast<Role>(role)) {
    case Role::Friend:
        addGuard(clone);
        break;
    case Role::Enemy:
        addAttacker(clone);
        clone.attack(Player::current());
        break;
    case Role::Bystander:
        break;
    }
}

void makeClone() {
    constexpr float distance = 2.0F; /* metres */
    const Player player = Player::current();
    const Vec3 forward = player.forward().horizontal();
    const PersonRequest request = {
        .model = player.model(),
        .position = player.position() + (forward * distance),
        .forward = forward * -1.0F,
    };
    if (!requestPerson(request, cloneAppeared)) {
        showProblem("Wait for the last one to appear.");
    }
}

void deleteClones() {
    const bool wereOthers = deleteCloneOfMyself();
    if (!clones.removeAll() && !wereOthers) {
        showProblem("There are no clones.");
    }
}

/* --- Passengers ------------------------------------------------------------------------------ */

constexpr const char *riderNames[] = {"Passers-by", "Gang members", "Police", nullptr};

int32_t riderKind;
bool alsoOutside; /* they hold on to the roof and the hood */

uint64_t randomRider() {
    switch (riderKind) {
    case 0:
        return randomModel(peopleGroups[peopleGroup::men + randomBelow(2)]); /* the women come after the men */
    case 1:
        return randomModel(peopleGroups[peopleGroup::gangs]);
    default:
        return randomModel(peopleGroups[peopleGroup::police]);
    }
}

/* People who ride along until they are let out, or until the player leaves the vehicle behind. */
class Passengers {
  public:
    void fillSeats();
    void letOut();
    void update();
    void forget() { *this = {}; }

    void appeared(const Person &person);

    /* Nobody else gets in. */
    void stop() { isFilling_ = false; }

    [[nodiscard]] bool isEmpty() const { return people_.isEmpty(); }

  private:
    static constexpr int32_t noSeat = -2;

    /* The next one without anybody in it, after those that were tried. One whose rider did not get in stays empty. */
    [[nodiscard]] int32_t freeSeat() const {
        const int32_t count = alsoOutside ? vehicle_.seatCount() : vehicle_.insideSeatCount();
        const int32_t end = count + seats::driver;
        for (int32_t seat = firstSeat_; seat < end; seat++) {
            if (vehicle_.isSeatFree(seat)) {
                return seat;
            }
        }
        return noSeat;
    }

    /* Holds on to the roof or the hood. */
    [[nodiscard]] bool isOutside(const Person &person) const {
        return menu::natives::pedSeat.call<int32_t>(person) >= vehicle_.insideSeatCount() + seats::driver;
    }

    /* A step away from where they hold on. */
    [[nodiscard]] Vec3 besideVehicle(const Person &person) const {
        constexpr float step = 0.5F; /* of the way from the middle of the vehicle */
        const Vec3 position = person.position();
        return position + ((position - vehicle_.position()).horizontal() * step);
    }

    void inviteNext();
    void sendOff();

    Vehicle vehicle_;
    Spawned<Person, 16> people_;
    int32_t seat_ = noSeat;                /* for the one who loads */
    int32_t firstSeat_ = seats::passenger; /* that was not tried yet */
    bool isFilling_ = false;
    bool isLeaving_ = false;
};

Passengers passengers;

void Passengers::fillSeats() {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
        return;
    }
    if (isLeaving_) {
        showProblem("Wait until the last ones are out.");
        return;
    }
    vehicle_ = vehicle;
    firstSeat_ = seats::passenger;
    isFilling_ = freeSeat() != noSeat;
    if (!isFilling_) {
        showProblem("There is no free seat.");
    }
}

void Passengers::inviteNext() {
    constexpr Vec3 above = {.z = 1.0F};
    constexpr float distance = 3.0F; /* metres */
    seat_ = freeSeat();
    if (seat_ == noSeat || Player::current().vehicle() != vehicle_) {
        isFilling_ = false;
        return;
    }
    requestPerson(
        {
            .model = randomRider(),
            .position = vehicle_.position() + (vehicle_.right().horizontal() * distance) + above,
            .forward = vehicle_.forward(),
        },
        [](const Person &person) { passengers.appeared(person); });
}

void Passengers::appeared(const Person &person) {
    if (!isFilling_ || !person || !vehicle_ || !vehicle_.isSeatFree(seat_)) {
        person.remove();
        isFilling_ = false;
        return;
    }
    firstSeat_ = seat_ + 1;
    people_.add(person);
    setGroup(person, PersonGroup::Player);
    menu::natives::pedIgnoreEvents.call(person, true); /* or they would jump out when they are scared */
    person.enter(vehicle_, seat_);
}

/* Asked to get out, those outside would use a door, and the one of the driver is among them. */
void Passengers::letOut() {
    isFilling_ = false;
    people_.forgetGone();
    isLeaving_ = !people_.isEmpty();
    for (const Person &person : people_) {
        if (!person.vehicle()) {
            continue;
        }
        if (isOutside(person)) {
            person.stop();
            person.setPosition(besideVehicle(person));
        } else {
            menu::natives::pedLeaveVehicle.call(person, 0, 0);
        }
    }
}

/* They walk on once they stand on the street. */
void Passengers::sendOff() {
    for (int32_t i = people_.size() - 1; i >= 0; i--) {
        const Person person = people_[i];
        if (!person.isAlive()) {
            people_.forget(person);
        } else if (!person.vehicle()) {
            setGroup(person, PersonGroup::None);
            menu::natives::pedIgnoreEvents.call(person, false);
            walkAround(person);
            people_.forget(person);
        }
    }
    isLeaving_ = !people_.isEmpty();
}

void Passengers::update() {
    constexpr uint32_t checkFrames = 30;
    constexpr float leftBehind = 60.0F; /* metres */
    if (isFilling_) {
        inviteNext();
    }
    if (people_.isEmpty() || frameNumber() % checkFrames != 0) {
        return;
    }
    people_.forgetGone();
    if (isLeaving_) {
        sendOff();
    } else if (!vehicle_ || Player::current().distanceTo(vehicle_) > leftBehind) {
        letOut();
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"clone_role", role, roleNames, 0},
    {"passenger_kind", riderKind, riderNames, 0},
    {"passengers_outside", alsoOutside, false},
};

constexpr Item cloneOfMeItems[] = {
    Choice("Clone of me", role, roleNames)
        .onConfirm(makeClone)
        .needs(needs<personNeeds, fightNeeds, natives::pedAccuracy, Person::followNeeds, Lookalike::needs>)
        .about("Cross puts somebody who looks just like you in front of you"),
};

constexpr Item deleteCloneItems[] = {
    Action("Remove clones", deleteClones)
        .foundBy("delete")
        .needs(needs<Entity::removeNeeds>)
        .about("Everybody made with Clone of me"),
};

constexpr Item passengerItems[] = {
    Choice("Who rides along", riderKind, riderNames).about("Who takes the seats with the row below"),
    Toggle("Also on the roof and hood", alsoOutside).about("Some vehicles have places outside to hold on to"),
    Action("Fill my vehicle with passengers", [] { passengers.fillSeats(); })
        .needs(needs<personNeeds, fightNeeds, Person::enterNeeds, Vehicle::seatNeeds, natives::pedVehicle,
                     Entity::removeNeeds, Entity::moveNeeds, natives::pedStopTasks, menu::natives::pedSeat,
                     menu::natives::pedLeaveVehicle, menu::natives::pedWander>)
        .about("People take all free seats and stay until you let them out"),
    Action("Let them out",
           [] {
               if (passengers.isEmpty()) {
                   showProblem("You have no passengers.");
               }
               passengers.letOut();
           })
        .needs(needs<Vehicle::seatNeeds, Entity::moveNeeds, natives::pedStopTasks, menu::natives::pedSeat,
                     menu::natives::pedLeaveVehicle, menu::natives::pedWander>)
        .about("Your passengers get out and walk away"),
};

} // namespace

void dressLikePlayer(const Person &person) {
    lookalike.dress(person);
}

const Feature companionsFeature = {
    .settings = settings,
    .init =
        [] {
            clones.forgetAll();
            lookalike.forget();
            passengers.forget();
        },
    .frame =
        [] {
            lookalike.update();
            passengers.update();
        },
    .stop =
        [] {
            passengers.stop();
            return true;
        },
};

const Rows cloneOfMeRows = cloneOfMeItems;
const Rows deleteCloneRows = deleteCloneItems;
const Rows passengerRows = passengerItems;
