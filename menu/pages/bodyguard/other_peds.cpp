#include "bodyguard/bodyguard.hpp"

#include "bodyguard/attack_vehicle.hpp"
#include "bodyguard/formation.hpp"
#include "common/arming.hpp"
#include "common/fight.hpp"
#include "common/open_place.hpp"
#include "common/people.hpp"
#include "common/spawned.hpp"

using namespace ol;

namespace {

constexpr const char *modelNames[] = {"Gangs", "Police", "Passers-by", "Dogs", nullptr};
constexpr int32_t modelGroups[] = {peopleGroup::gangs, peopleGroup::police, peopleGroup::men};
constexpr int32_t dogs = count(modelGroups);
static_assert(count(modelNames) == dogs + 2, "one name for each group, and the dogs");

constexpr const char *petNames[] = {"German shepherd", "Doberman", "Border collie", nullptr};
constexpr uint64_t petModels[] = {0x1cfe14f55d98ce23, 0x72fa12a8666efef6, 0xdbba7c3d07b76953};
static_assert(count(petNames) == count(petModels) + 1, "one name for each pet");

int32_t model;
int32_t amount;
int32_t pet;
bool petFights;

Spawned<Person, 16> attackers;
Spawned<Person, 16> sentries;
Spawned<Person, 1> pets;
int32_t wanted; /* attackers still to come */
AttackVehicle attackVehicle;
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
        showProblem("The attacker did not load. Try again.");
        return;
    }
    addAttacker(person);
    person.attack(Player::current());
}

void sentryAppeared(const Person &person) {
    if (!person) {
        showProblem("The sentry did not load. Try again.");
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
        showProblem("Your pet did not load. Try again.");
    }
}

void spawnNext() {
    constexpr float nearest = 12.0F; /* metres */
    constexpr float farthest = 20.0F;
    const Player player = Player::current();
    const Vec3 place = openPlaceAround(player, nearest, farthest);
    const PersonRequest request = {
        .model = nextModel(),
        .position = place,
        .forward = (player.position() - place).horizontal(),
    };
    if (requestPerson(request, attackerAppeared)) {
        wanted--;
    }
}

/* --- One of a kind --------------------------------------------------------------------------- */

void spawnAhead(uint64_t personModel, PersonReady ready) {
    constexpr float distance = 2.0F; /* metres */
    const Player player = Player::current();
    const Vec3 forward = player.forward();
    const Vec3 place = openPlaceAlong(player, forward.horizontal() * distance);
    requestPerson({.model = personModel, .position = place, .forward = forward}, ready);
}

void spawnPet() {
    petOrders.forget();
    spawnAhead(petModels[pet], petAppeared);
}

bool removeAttackers() {
    wanted = 0;
    const bool any = attackers.removeAll();
    return attackVehicle.remove() || any;
}

void deleteAttackers() {
    if (!removeAttackers()) {
        showProblem("There are no attackers.");
    }
}

void deleteAll() {
    removeAttackers();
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
    } else {
        attackVehicle.update();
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
    attackVehicle.forget();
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

constexpr Item spawnedPedItems[] = {
    Action("Remove everybody I added", deleteAll)
        .needs(removeNeeds)
        .about("Attackers, sentries and your pet; not your bodyguards"),
};

constexpr Item petItems[] = {
    Choice("Pet", pet, petNames)
        .onConfirm(spawnPet)
        .needs(needs<personNeeds, formationNeeds, fightNeeds>)
        .about("Cross brings it; it walks beside you, and there is one at a time"),
    Toggle("Pet fights for me", petFights)
        .needs(needs<fightNeeds>)
        .about("It attacks the same people as your bodyguards do"),
};

constexpr Item enemyItems[] = {
    Choice("Who they are", model, modelNames).about("For attackers and sentries"),
    Number("How many", amount, amountRange).about("How many attackers come on foot"),
    Action("Attackers on foot", [] { wanted = amount; })
        .foundBy("spawn")
        .needs(fighterNeeds)
        .about("They come from 12 to 20 m away and attack you"),
    Action("Attackers in a parked vehicle", [] { attackVehicle.sendCar(); })
        .needs(needs<AttackVehicle::carNeeds>)
        .about("Two of them take a parked vehicle near you"),
    Action("Attackers in a helicopter", [] { attackVehicle.sendHelicopter(); })
        .needs(needs<AttackVehicle::helicopterNeeds>)
        .about("A pilot and gunners who fly after you"),
    Action("Put a sentry here", [] { spawnAhead(nextModel(), sentryAppeared); })
        .needs(fighterNeeds)
        .about("Somebody on your side who stays here and fights"),
    Action("Remove attackers", deleteAttackers)
        .foundBy("delete")
        .needs(removeNeeds)
        .about("Also those in a vehicle or a helicopter"),
};

} // namespace

uint64_t attackerModel() {
    return randomModel(peopleGroups[modelGroups[model == dogs ? 0 : model]]);
}

void addAttacker(const Person &person) {
    constexpr int32_t accuracy = 25;
    attackers.add(person);
    prepareFighter(person, PersonGroup::HatesPlayer, accuracy);
}

const Feature otherPedsFeature = {
    .settings = settings,
    .init = reset,
    .frame = frame,
    .stop =
        [] {
            deleteAll();
            return true;
        },
};

const Rows spawnedPedRows = spawnedPedItems;
const Rows petRows = petItems;
const Rows enemyRows = enemyItems;
