#include "bodyguard/bodyguard.hpp"

#include "bodyguard/formation.hpp"
#include "common/arming.hpp"
#include "common/fight.hpp"
#include "common/people.hpp"
#include "common/spawned.hpp"

using namespace ol;

namespace {

constexpr const char *modelNames[] = {"Gangs", "Police", "Pedestrians", "Dogs", nullptr};
constexpr int32_t modelGroups[] = {peopleGroup::gangs, peopleGroup::police, peopleGroup::men};
constexpr int32_t dogs = count(modelGroups);
static_assert(count(modelNames) == dogs + 2, "one name for each group, and the dogs");

constexpr const char *petNames[] = {"German shepherd", "Doberman", "Border collie", nullptr};
constexpr uint64_t petModels[] = {0x1cfe14f55d98ce23, 0x72fa12a8666efef6, 0xdbba7c3d07b76953};
static_assert(count(petNames) == count(petModels) + 1, "one name for each pet");

constexpr int32_t noSeat = -2;

int32_t model;
int32_t amount;
int32_t pet;
bool petFights;

Spawned<Person, 16> attackers;
Spawned<Person, 16> sentries;
Spawned<Person, 1> pets;
int32_t wanted;              /* attackers still to come */
int32_t seatWanted = noSeat; /* in the car, for the next one of them */
Vehicle car;
Person petTarget;
Arming arming;
FormationOrders petOrders;

uint64_t nextModel() {
    if (model == dogs) {
        return petModels[randomBelow(count(petModels))];
    }
    return randomModel(peopleGroups[modelGroups[model]]);
}

void prepareFighter(const Person &person, PersonGroup group, int32_t accuracy) {
    setGroup(person, group);
    makeBrave(person);
    person.setAccuracy(accuracy);
    if (!person.isAnimal()) {
        arming.give(person, guardWeapon());
    }
}

void attackerAppeared(const Person &person) {
    if (!person) {
        wanted = 0;
        showHelp("The attacker did not load. Try again.");
        return;
    }
    attackers.add(person);
    prepareFighter(person, PersonGroup::HatesPlayer, 25);
    person.attack(Player::current());
}

void sentryAppeared(const Person &person) {
    if (!person) {
        showHelp("The sentry did not load. Try again.");
        return;
    }
    sentries.add(person);
    prepareFighter(person, PersonGroup::Player, 60);
}

void petAppeared(const Person &animal) {
    if (animal) {
        pets.add(animal);
        setGroup(animal, PersonGroup::Player);
        makeBrave(animal);
    } else {
        showHelp("Your pet did not load. Try again.");
    }
}

void spawnNext() {
    constexpr float nearest = 12.0F; /* metres */
    constexpr float farthest = 20.0F;
    const Vec3 player = Player::current().position();
    const Vec3 place = randomAround(player, nearest, farthest);
    const PersonRequest request = {
        .model = nextModel(),
        .position = place,
        .forward = (player - place).horizontal(),
    };
    if (requestPerson(request, attackerAppeared)) {
        wanted--;
    }
}

/* --- Attackers in a car ---------------------------------------------------------------------- */

/* The nearest parked one that is not right next to the player: it stands on a street, and nobody misses it.
   One on another floor of a car park would not find its way. */
Vehicle findParkedCar() {
    constexpr float nearest = 20.0F; /* metres */
    constexpr float farthest = 120.0F;
    static constexpr float highest = 4.0F;
    static Vehicle found;
    static float best;
    found = {};
    best = farthest;
    eachNear(EntityKind::Vehicle, farthest, [](const Entity &entity) {
        const Vehicle vehicle = entity.asVehicle();
        const Vec3 way = vehicle.position() - Player::current().position();
        const float distance = way.length();
        const bool isLevel = way.z > -highest && way.z < highest;
        const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(vehicle.model()));
        const bool isCar = info && info->kind <= VehicleKind::Van;
        if (isCar && isLevel && distance > nearest && distance < best && vehicle.isStreetLife() &&
            vehicle.isSeatFree(seats::driver) && vehicle.isSeatFree(seats::passenger)) {
            found = vehicle;
            best = distance;
        }
    });
    return found;
}

void riderAppeared(const Person &person) {
    const int32_t seat = seatWanted;
    seatWanted = seat == seats::driver && person ? seats::passenger : noSeat;
    if (!person || !car) {
        person.remove();
        seatWanted = noSeat;
        showHelp("The attackers did not get their car. Try again.");
        return;
    }
    attackers.add(person);
    person.enter(car, seat);
    prepareFighter(person, PersonGroup::HatesPlayer, 25);
    if (seat == seats::driver) {
        car.startEngine();
        menu::natives::pedDriverSkill.call(person, 1.0F);
    }
    person.attack(Player::current());
}

void spawnRider() {
    if (!car) {
        seatWanted = noSeat;
        return;
    }
    constexpr Vec3 above = {.z = 1.0F};
    constexpr float distance = 3.0F; /* metres */
    const PersonRequest request = {
        .model = randomModel(peopleGroups[modelGroups[model == dogs ? 0 : model]]),
        .position = car.position() + (car.right().horizontal() * distance) + above,
        .forward = car.forward(),
    };
    requestPerson(request, riderAppeared);
}

void sendCar() {
    if (seatWanted != noSeat) {
        return;
    }
    car = findParkedCar();
    if (car) {
        seatWanted = seats::driver;
    } else {
        showHelp("There is no parked car near.");
    }
}

/* --- One of a kind --------------------------------------------------------------------------- */

void spawnAhead(uint64_t personModel, PersonReady ready) {
    constexpr float distance = 2.0F; /* metres */
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    const Vec3 place = player.position() + (forward.horizontal() * distance);
    requestPerson({.model = personModel, .position = place, .forward = forward}, ready);
}

void spawnPet() {
    petOrders.forget();
    spawnAhead(petModels[pet], petAppeared);
}

void deleteAttackers() {
    wanted = 0;
    seatWanted = noSeat;
    if (!attackers.removeAll()) {
        showHelp("There are no attackers.");
    }
}

void deleteAll() {
    wanted = 0;
    seatWanted = noSeat;
    attackers.removeAll();
    sentries.removeAll();
    pets.removeAll();
}

/* Returns whether it has somebody to attack. An order starts an attack from the beginning, so it is given once. */
bool letPetFight() {
    const Person target = petFights ? findTarget() : Person();
    if (target && target != petTarget) {
        petOrders.forget();
        for (const Person &animal : pets) {
            animal.attack(target);
        }
    }
    petTarget = target;
    return static_cast<bool>(target);
}

void equipAll(List<const Person> people) {
    for (const Person &person : people) {
        person.inventory().equip(guardWeapon());
    }
}

void frame() {
    constexpr uint32_t placeFrames = 15;
    constexpr float petSpacing = 1.5F; /* metres */
    if (wanted > 0) {
        spawnNext();
    } else if (seatWanted != noSeat) {
        spawnRider();
    }
    if (arming.isDone()) {
        attackers.forgetGone();
        sentries.forgetGone();
        equipAll(attackers);
        equipAll(sentries);
    }
    if (!pets.isEmpty() && frameNumber() % placeFrames == 0) {
        pets.forgetGone();
        if (!letPetFight()) {
            petOrders.update(pets, Formation::Beside, petSpacing);
        }
    }
}

void reset() {
    attackers.forgetAll();
    sentries.forgetAll();
    pets.forgetAll();
    wanted = 0;
    seatWanted = noSeat;
    arming.forget();
}

constexpr IntRange amountRange = {.min = 1, .max = 6, .step = 1, .initial = 1};

constexpr Setting settings[] = {
    {"attacker_model", model, modelNames, 0},
    {"attacker_count", amount, amountRange},
    {"pet", pet, petNames, 0},
    {"pet_fights", petFights, true},
};

constexpr const OffsetId *fighterNeeds = needs<personNeeds, fightNeeds, natives::pedAccuracy>;
constexpr const OffsetId *removeNeeds = needs<Entity::removeNeeds>;

constexpr Item items[] = {
    Section("Attackers"),
    Choice("Model", model, modelNames),
    Number("Count", amount, amountRange),
    Action("Spawn attackers", [] { wanted = amount; }).needs(fighterNeeds),
    Action("Attackers in a parked car", sendCar)
        .needs(needs<personNeeds, fightNeeds, natives::pedAccuracy, nearbyNeeds, Vehicle::seatNeeds,
                     Vehicle::engineNeeds, Person::enterNeeds, menu::natives::pedDriverSkill>),
    Action("Sentry here", [] { spawnAhead(nextModel(), sentryAppeared); }).needs(fighterNeeds),
    Action("Delete attackers", deleteAttackers).needs(removeNeeds),
    Section("Pet"),
    Choice("Pet", pet, petNames).onConfirm(spawnPet).needs(needs<personNeeds, formationNeeds, fightNeeds>),
    Toggle("Pet fights for me", petFights).needs(needs<fightNeeds>),
    Section("Clean up"),
    Action("Delete spawned peds", deleteAll).needs(removeNeeds),
};

} // namespace

const Feature otherPedsFeature = {.settings = settings, .init = reset, .frame = frame};

const Page otherPedsPage = {.title = "Other peds", .items = items};
