#include "common/fixed_list.hpp"
#include "common/game_marks.hpp"
#include "teleport/teleport.hpp"
#include "vehicle/garage.hpp"

using namespace ol;

namespace {

int32_t seatChoice;
int32_t leastDistance;

constexpr const char *seatNames[] = {"Driver", "Passenger", nullptr};

int32_t wantedSeat() {
    return seatChoice == 0 ? seats::driver : seats::passenger;
}

/* The first one is any type, and the others are in the order of VehicleKind. */
constexpr const char *typeNames[] = {
    "Any",      "Super",    "Sports",     "Muscle",     "Coupe",   "Sedan",   "Compact", "SUV",
    "Pickup",   "Off-road", "Van",        "Motorcycle", "Bicycle", "Truck",   "Service", "Emergency",
    "Military", "Boat",     "Helicopter", "Plane",      "Train",   "Trailer", nullptr,
};
static_assert(count(typeNames) == vehicleKinds + 2, "one name for each kind of vehicle");

int32_t typeChoice;

bool isWantedType(const Vehicle &vehicle) {
    if (typeChoice == 0) {
        return true;
    }
    const VehicleInfo *info = infoOf(static_cast<VehicleModel>(vehicle.model()));
    return info && static_cast<int32_t>(info->kind) == typeChoice - 1;
}

bool hasFreeSeat(const Vehicle &vehicle) {
    return wantedSeat() - seats::driver < vehicle.seatCount() && vehicle.isSeatFree(wantedSeat());
}

Vehicle findNearest() {
    const Player player = Player::current();
    const Vec3 center = player.position();
    const uintptr_t own = player.vehicle().object();
    const auto least = static_cast<float>(leastDistance);
    Vehicle nearest;
    float best = 0.0F;
    for (const uintptr_t object : EntityList(EntityKind::Vehicle)) {
        const float distance = center.distanceSquared(objectPosition(object));
        if (object == own || distance < least * least || (nearest && distance >= best)) {
            continue;
        }
        if (const Vehicle vehicle = Entity::of(object).asVehicle(); isWantedType(vehicle) && hasFreeSeat(vehicle)) {
            nearest = vehicle;
            best = distance;
        }
    }
    return nearest;
}

void enter(const Vehicle &vehicle, const char *otherwise) {
    if (vehicle) {
        Player::current().enter(vehicle, wantedSeat());
    } else {
        showProblem(otherwise);
    }
}

void enterNearest() {
    enter(findNearest(), "There is no vehicle near you.");
}

/* --- Personal vehicles ----------------------------------------------------------------------- */

constexpr int32_t mostPersonal = 16;
int32_t personalChoice;
const char *personalNames[mostPersonal + 2] = {"None", nullptr};

/* The game shows them on the map. Those far away are not in the world, so the player goes there first and gets in once
 * the vehicle is there. */
class PersonalVehicles {
  public:
    void collect() {
        const Vec3 center = Player::current().position();
        marks_.clear();
        for (const GameMark &mark : GameMarks()) {
            if (mark.style == markStyles::personalVehicle && !marks_.add(mark)) {
                break;
            }
        }
        addKept();
        for (int32_t i = 0; i < marks_.size(); i++) {
            TextWriter text(texts_[i]);
            text.append(i + 1, ": ", static_cast<int32_t>(center.distance(marks_[i].position)), " m");
            personalNames[i] = texts_[i];
        }
        personalNames[marks_.size()] = marks_.isEmpty() ? "None" : nullptr;
        personalNames[marks_.size() + 1] = nullptr;
        personalChoice = personalChoice < marks_.size() ? personalChoice : 0;
    }

    /* Those that the menu keeps are here too: the game does not always give them a mark. */
    void addKept() {
        constexpr float near = 10.0F; /* metres */
        Vehicle kept[mostPersonal];
        const int32_t keptCount = areKnown(needs<natives::entityPosition>) ? keptVehiclesOut(kept) : 0;
        for (int32_t i = 0; i < keptCount; i++) {
            const Vec3 place = kept[i].position();
            bool isMarked = false;
            for (const GameMark &mark : marks_) {
                isMarked = isMarked || mark.position.distance(place) < near;
            }
            if (!isMarked && !marks_.add({.position = place})) {
                break;
            }
        }
    }

    void go() {
        if (marks_.isEmpty()) {
            showProblem("The map shows no personal vehicle.");
            return;
        }
        const GameMark now = GameMarks().find(marks_[personalChoice].number);
        place_ = now ? now.position : marks_[personalChoice].position;
        if (enterThere()) {
            return;
        }
        constexpr Vec3 beside = {.x = 3.0F};
        isWaiting_ = teleportToMark(place_ + beside);
        waited_ = 0;
    }

    void update() {
        constexpr uint32_t patience = 150; /* frames */
        if (!isWaiting_ || Player::isTeleporting()) {
            return;
        }
        isWaiting_ = !enterThere() && ++waited_ < patience;
    }

    void reset() { isWaiting_ = false; }

  private:
    /* Returns false when it is not in the world yet. */
    [[nodiscard]] bool enterThere() const {
        constexpr float reach = 4.0F; /* metres */
        const Player player = Player::current();
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const uintptr_t object : EntityList(EntityKind::Vehicle)) {
            if (place_.distanceSquared(objectPosition(object)) > reach * reach) {
                continue;
            }
            const Vehicle vehicle = Entity::of(object).asVehicle();
            if (player.vehicle() == vehicle) {
                return true;
            }
            if (vehicle.isSeatFree(seats::driver)) {
                player.enter(vehicle, seats::driver);
                return true;
            }
        }
        return false;
    }

    FixedList<GameMark, mostPersonal> marks_;
    char texts_[mostPersonal][16] = {};
    Vec3 place_;
    uint32_t waited_ = 0;
    bool isWaiting_ = false;
};

PersonalVehicles personalVehicles;

void launch() {
    constexpr Vec3 up = {.z = 1.0F};
    constexpr float speed = 40.0F;
    Player::current().lastVehicle().push(up, speed);
}

constexpr IntRange distanceRange = {.min = 0, .max = 500, .step = 10, .initial = 0};

constexpr Setting settings[] = {
    {"teleport_seat", seatChoice, seatNames, 0},
    {"teleport_min_distance", leastDistance, distanceRange},
    {"teleport_vehicle_type", typeChoice, typeNames, 0},
};

constexpr Item items[] = {
    Choice("Nearest vehicle", seatChoice, seatNames)
        .onConfirm(enterNearest)
        .needs(needs<Person::enterNeeds, Vehicle::seatNeeds, nearbyNeeds>)
        .about("Cross puts you in it, on this seat"),
    Choice("Nearest of a kind", typeChoice, typeNames)
        .onConfirm(enterNearest)
        .needs(needs<Person::enterNeeds, Vehicle::seatNeeds, nearbyNeeds>)
        .about("Only this kind; Cross puts you in the nearest one"),
    Number("Not closer than", leastDistance, distanceRange, " m")
        .about("The two rows above skip vehicles that are closer than this"),
    Choice("Last used vehicle", seatChoice, seatNames)
        .onConfirm([] { enter(Player::current().lastVehicle(), "You have not used a vehicle yet."); })
        .needs(needs<Person::enterNeeds>)
        .about("Cross puts you in it, on this seat"),
    Choice("Personal vehicle", personalChoice, personalNames)
        .onConfirm([] { personalVehicles.go(); })
        .needs(needs<Person::enterNeeds, Vehicle::seatNeeds, nearbyNeeds, Player::teleportNeeds,
                     menu::addresses::mapMarks>)
        .about("Those on the map and those that the menu keeps; Cross takes you there and puts you in"),
    Action("Launch my vehicle into the sky", launch)
        .needs(needs<Entity::velocityNeeds>)
        .about("The vehicle you used last flies straight up"),
};

} // namespace

const Feature toVehiclesFeature = {
    .settings = settings,
    .init = [] { personalVehicles.reset(); },
    .frame = [] { personalVehicles.update(); },
};

const Page toVehiclesPage = {
    .title = "Vehicles",
    .items = items,
    .opened = [](const Page & /*page*/) { personalVehicles.collect(); },
    .hasFixedRows = true,
};
