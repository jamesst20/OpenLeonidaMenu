#include "bodyguard/bodyguard.hpp"

#include "adult/adult.hpp"
#include "bodyguard/formation.hpp"
#include "common/arming.hpp"
#include "common/arranged.hpp"
#include "common/arrow.hpp"
#include "common/catalog_name.hpp"
#include "common/fight.hpp"
#include "common/fixed_list.hpp"
#include "common/open_place.hpp"
#include "common/people.hpp"
#include "common/saved_model.hpp"
#include "common/spawned.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

constexpr int32_t mostGuards = FormationOrders::most;

constexpr Weapon weapons[] = {
    Weapon::None,    Weapon::GirardiES9, Weapon::AdBPD90, Weapon::FortuneAndSonMoreland850,
    Weapon::Duke556, Weapon::KozlovKZ59, Weapon::AdBM350,
};
constexpr const char *weaponNames[] = {
    "None", "Girardi ES9", "AdB PD-90", "Fortune & Son Moreland 850", "Duke 556", "Kozlov KZ-59", "AdB M350", nullptr,
};
static_assert(count(weaponNames) == count(weapons) + 1, "one name for each weapon");

/* Whom they attack without being told. */
enum class Targets : int32_t { Enemies, PoliceToo, Everybody, Nobody };
constexpr const char *targetNames[] = {"My enemies", "The police too", "Everybody near", "Nobody", nullptr};

int32_t amount;
int32_t weapon;
int32_t targets;
bool invincible;
bool following;
bool attackTarget;
bool holdFire;
int32_t chaseDistance;
int32_t formation;
int32_t spacing;
const CatalogEntry *model; /* of new guards, or nullptr for a random one each time */
uint32_t savedModel[2];
bool randomOutfits;
int32_t chosen;                                                       /* the guard to delete, from 1 */
IntRange chosenRange = {.min = 1, .max = 1, .step = 1, .initial = 1}; /* to the last one there is */

Spawned<Person, mostGuards> guards;
int32_t wanted; /* still to come */
FormationOrders orders;
FormationOrders outsideOrders; /* for guards that the crew has no room for */
Arming arming;
float fightLeft; /* seconds, after the player shot */
bool isFighting;
Spawned<Person, mostGuards> attacking; /* those who were told to */

/* The number of the crew that somebody belongs to, or -1. */
int32_t crewOf(const Person &person) {
    constexpr int32_t none = -1;
    auto *const find = menu::addresses::crewMember.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = person.object();
    const uintptr_t member = find && object ? find(memory::read<uint32_t>(object + values::entityId.get())) : 0;
    if (!member || memory::read<int32_t>(member + menu::values::crewMemberCrews.get()) <= 0) {
        return none;
    }
    return memory::read<uint8_t>(member + menu::values::crewMemberCrew.get());
}

/* --- New guards ------------------------------------------------------------------------------ */

void appeared(const Person &guard) {
    if (guard) {
        addGuard(guard);
        if (randomOutfits) {
            dressRandomly(guard);
        }
    } else {
        wanted = 0;
        showProblem("The bodyguard did not load. Try again.");
    }
}

uint64_t nextModel() {
    constexpr int32_t armedGroups = 3; /* the police, emergency services and gangs */
    return model ? model->id : randomModel(peopleGroups[peopleGroup::police + randomBelow(armedGroups)]);
}

void spawnNext() {
    constexpr float nearest = 2.0F; /* metres */
    constexpr float farthest = 5.0F;
    const Player player = Player::current();
    const PersonRequest request = {
        .model = nextModel(),
        .position = openPlaceAround(player, nearest, farthest),
        .forward = player.forward(),
    };
    if (requestPerson(request, appeared)) {
        wanted--;
    }
}

/* --- What they do ---------------------------------------------------------------------------- */

bool mayShoot() {
    return !holdFire || fightLeft > 0.0F;
}

Person aimedPerson() {
    constexpr float reach = 150.0F;
    RayEnd aim;
    if (!attackTarget || !padInput().isHeld(buttons::l2) || !cameraRay(reach, aim)) {
        return {};
    }
    const Person person = aim.entity.asPerson();
    return guards.has(person) ? Person() : person;
}

bool isTarget(const Person &person) {
    switch (static_cast<Targets>(targets)) {
    case Targets::Enemies:
        return isEnemy(person);
    case Targets::PoliceToo:
        return isEnemy(person) || (groupOf(person) == PersonGroup::Police && person.isAlive());
    case Targets::Everybody:
        return person.isOut() && person.isAlive() && !person.isAnimal() && !guards.has(person) && !isFriend(person);
    case Targets::Nobody:
        break;
    }
    return false;
}

/* The same one until the fight is over, or else the nearest. */
Person nearestTarget() {
    constexpr float radius = 40.0F;
    static Person nearest;
    static float best;
    if (nearest && nearest.distanceTo(Player::current()) < radius && isTarget(nearest)) {
        return nearest;
    }
    nearest = {};
    best = radius;
    eachNear(EntityKind::Person, radius, [](const Entity &entity) {
        const Person person = entity.asPerson();
        const float distance = person.distanceTo(Player::current());
        if (distance < best && isTarget(person)) {
            nearest = person;
            best = distance;
        }
    });
    return nearest;
}

void forgetOrders() {
    orders.forget();
    outsideOrders.forget();
}

/* An order starts an attack from the beginning, so everybody gets it only once. Nobody in the player's crew obeys it:
 * they stay with the player. */
void attackOnce(const Person &guard, const Person &target) {
    if (target && !attacking.has(guard)) {
        natives::pedLeaveCrew.call(guard);
        guard.attack(target);
        attacking.add(guard);
    }
}

void endFight() {
    for (const Person &guard : guards) {
        if (following && !isInConvoy(guard)) {
            guard.followPlayer();
        }
    }
}

void think() {
    static Person target;
    const Person found = findTarget();
    if (found != target) {
        target = found;
        attacking.forgetAll();
    }
    attacking.forgetGone();
    if (isFighting != static_cast<bool>(found)) {
        isFighting = !isFighting;
        forgetOrders();
        if (!isFighting) {
            endFight();
        }
    }
    for (const Person &guard : guards) {
        if (isInConvoy(guard)) {
            if (!isDrivingInConvoy(guard)) {
                attackOnce(guard, target);
            }
        } else if (guard.distanceTo(Player::current()) > static_cast<float>(chaseDistance)) {
            guard.stop();
            forgetOrders();
            if (following && attacking.has(guard)) {
                guard.followPlayer();
            }
            attacking.forget(guard);
        } else {
            attackOnce(guard, target);
        }
    }
}

bool isAnyInConvoy() {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Person &guard : guards) {
        if (isInConvoy(guard)) {
            return true;
        }
    }
    return false;
}

/* The game leads its crew itself, but only has room for 19 people in one. */
void leadOutsiders() {
    constexpr float farAround = 4.0F; /* metres, to leave room for the crew */
    const int32_t crew = crewOf(Player::current());
    FixedList<Person, mostGuards> outsiders;
    for (const Person &guard : guards) {
        if (crewOf(guard) != crew) {
            outsiders.add(guard);
        }
    }
    outsideOrders.update(outsiders, Formation::Circle, farAround);
}

void walkAlong() {
    if (Player::current().vehicle() || isAnyInConvoy()) {
        forgetOrders();
        return;
    }
    orders.update(guards, static_cast<Formation>(formation), static_cast<float>(spacing));
    if (static_cast<Formation>(formation) == Formation::Loose) {
        leadOutsiders();
    } else {
        outsideOrders.forget();
    }
}

void writeChosen(TextWriter &out, const Item & /*item*/) {
    if (guards.isEmpty()) {
        out.write("None");
    } else {
        out.write("{1} of {2}", chosen, chosenRange.max);
    }
}

/* An arrow shows the player who is about to go. */
void updateChosen() {
    chosenRange.max = guards.isEmpty() ? 1 : guards.size();
    chosen = clamp(chosen, 1, chosenRange.max);
    constexpr int32_t rowsAboutOne = 2; /* the first ones of the page */
    const Item *const selected = selectedItem();
    if (selected && isOneOf(*selected, {removeGuardRows.begin(), rowsAboutOne}) && !guards.isEmpty()) {
        showArrow(guards[chosen - 1]);
    }
}

void frame() {
    constexpr uint32_t placeFrames = 15;
    constexpr uint32_t thinkFrames = 30;
    constexpr float fightSeconds = 10.0F;
    if (wanted > 0) {
        spawnNext();
    }
    if (isPlayerShooting()) {
        fightLeft = fightSeconds;
    } else if (fightLeft > 0.0F) {
        fightLeft -= frameSeconds();
    }
    guards.forgetGone();
    updateChosen();
    if (guards.isEmpty()) {
        return;
    }
    if (following && !isFighting && frameNumber() % placeFrames == 0) {
        walkAlong();
    }
    if (frameNumber() % thinkFrames == 0) {
        think();
    }
    if (arming.isDone()) {
        eachGuard([](const Person &guard) { guard.inventory().equip(guardWeapon()); });
        attacking.forgetAll(); /* without a gun they gave up */
    }
}

/* --- The page -------------------------------------------------------------------------------- */

void changeInvincible() {
    eachGuard([](const Person &guard) { guard.setInvincible(invincible); });
}

void changeFollowing() {
    forgetOrders();
    attacking.forgetAll();
    if (following) {
        eachGuard([](const Person &guard) { guard.followPlayer(); });
    } else {
        eachGuard([](const Person &guard) { guard.stopFollowing(); });
    }
}

void giveWeapon() {
    guards.forgetGone();
    if (guards.isEmpty() || guardWeapon() == Weapon::None) {
        showProblem("Choose a weapon and get a bodyguard first.");
    }
    eachGuard([](const Person &guard) { arming.give(guard, guardWeapon()); });
}

void reviveNear() {
    constexpr float radius = 5.0F;
    static bool any;
    any = false;
    eachNear(EntityKind::Person, radius, [](const Entity &entity) {
        const Person person = entity.asPerson();
        if (!person.isAlive()) {
            person.revive();
            any = true;
        }
    });
    if (!any) {
        showProblem("There is nobody dead next to you.");
    }
}

void deleteOne() {
    guards.forgetGone();
    if (!guards.remove(chosen - 1)) {
        showProblem("There is no bodyguard with that number.");
    }
}

void deleteAll() {
    wanted = 0;
    if (!guards.removeAll()) {
        showProblem("There are no bodyguards.");
    }
}

/* --- Others who follow the player ------------------------------------------------------------- */

constexpr int32_t mostCompanions = mostGuards + 20; /* with a whole crew of others */

/* The guards who follow and everybody else in the player's crew, but not who belongs to a mission. */
FixedList<Person, mostCompanions> companions() {
    constexpr float radius = 200.0F;
    static FixedList<Person, mostCompanions> found;
    static int32_t crew;
    found.clear();
    crew = crewOf(Player::current());
    if (crew < 0) {
        return found;
    }
    eachNear(EntityKind::Person, radius, [](const Entity &entity) {
        const Person person = entity.asPerson();
        const bool isGuard = guards.has(person) && (following || attacking.has(person) || crewOf(person) == crew);
        if (isGuard || (crewOf(person) == crew && !person.isFromMission())) {
            found.add(person);
        }
    });
    return found;
}

void sendAway() {
    const FixedList<Person, mostCompanions> people = companions();
    for (const Person &person : people) {
        person.stopFollowing();
        if (guards.has(person)) {
            person.setInvincible(false);
            guards.forget(person);
        }
        walkAround(person);
    }
    forgetOrders();
    if (people.isEmpty()) {
        showProblem("Nobody follows you.");
    }
}

void deleteCompanions() {
    const FixedList<Person, mostCompanions> people = companions();
    for (const Person &person : people) {
        person.remove();
    }
    if (people.isEmpty()) {
        showProblem("Nobody follows you.");
    }
}

/* Fills the free seats of the player's vehicle. */
void takeAlong() {
    static Vehicle vehicle;
    vehicle = Player::current().vehicle();
    guards.forgetGone();
    if (!vehicle || guards.isEmpty()) {
        showProblem("Get in a vehicle and get a bodyguard first.");
        return;
    }
    eachGuard([](const Person &guard) {
        const int32_t seatCount = vehicle.insideSeatCount() + seats::driver;
        for (int32_t seat = seats::passenger; seat < seatCount && guard.vehicle() != vehicle; seat++) {
            if (vehicle.isSeatFree(seat)) {
                guard.enter(vehicle, seat);
                return;
            }
        }
    });
}

void killAll() {
    eachGuard([](const Person &guard) { guard.kill(); });
    guards.forgetAll();
}

void reset() {
    model = entryIn(peopleGroups, modelAt(savedModel, 0));
    guards.forgetAll();
    wanted = 0;
    chosen = 1;
    fightLeft = 0.0F;
    isFighting = false;
    attacking.forgetAll();
    arming.forget();
    forgetOrders();
}

constexpr IntRange amountRange = {.min = 1, .max = mostGuards, .step = 1, .initial = 1};
constexpr IntRange chaseRange = {.min = 10, .max = 150, .step = 10, .initial = 60};
constexpr IntRange spacingRange = {.min = 1, .max = 8, .step = 1, .initial = 2};

LastUsed lastModels;

const Setting settings[] = {
    {"last_guards", lastModels.numbers()},
    {"guard_count", amount, amountRange},
    {"guard_chase", chaseDistance, chaseRange},
    {"guard_weapon", weapon, weaponNames, 1},
    {"guard_invincible", invincible, true},
    {"guard_attack", attackTarget, true},
    {"guard_follow", following, true},
    {"guard_hold_fire", holdFire, false},
    {"guard_formation", formation, formationNames, 0},
    {"guard_spacing", spacing, spacingRange},
    {"guard_targets", targets, targetNames, 0},
    {"guard_model", savedModel},
    {"guard_random_outfit", randomOutfits, false},
};

extern Page modelPage;

void chooseModel(const CatalogEntry &entry) {
    lastModels.add(entry);
    model = &entry;
    putModel(savedModel, 0, entry.id);
    showHelp(Name{personName(entry.id)});
    closePage(modelPage);
}

void chooseRandomModel() {
    model = nullptr;
    putModel(savedModel, 0, 0);
    showHelp("Random");
    closePage(modelPage);
}

void writeModel(TextWriter &out) {
    out.append(model ? RowText(Name{personName(model->id)}) : "Random");
}

void openModels(const Page & /*page*/) {
    static constexpr Item random = Action("Random", chooseRandomModel)
                                       .foundBy("everyone different")
                                       .about("Each new guard is somebody else: police, emergency services or gangs");
    static Catalog models;
    models = {
        .groups = peopleGroups,
        .choose = chooseModel,
        .above = &random,
        .areNames = true,
        .lastUsed = &lastModels,
        .gameNameOf = guideNameOf,
    };
    models.open(modelPage);
}

Page modelPage = {.title = "Who they are", .opened = openModels, .keepsRows = true};

constexpr const OffsetId *removeNeeds = needs<Entity::removeNeeds>;
constexpr auto companionNeeds = listOf<nearbyNeeds, menu::addresses::crewMember>;

constexpr Item followerItems[] = {
    Action("Send everybody away", sendAway)
        .needs(needs<companionNeeds, Person::followNeeds, menu::natives::pedWander>)
        .about("They walk off and are normal people again; not those of a mission"),
    Action("Remove everybody who follows me", deleteCompanions)
        .foundBy("delete")
        .needs(needs<companionNeeds, Entity::removeNeeds>)
        .about("They are gone at once; not those of a mission"),
};

constexpr Item spawnGuardItems[] = {
    Action("Get bodyguards", [] { wanted = amount; })
        .foundBy("spawn")
        .needs(needs<newGuardNeeds>)
        .about("As many as How many says; up to 50 at the same time"),
    Number("How many", amount, amountRange).about("How many come when you press Get bodyguards"),
    Submenu("Who they are", modelPage)
        .shows(writeModel)
        .about("The character that new guards are, or a random one each time"),
    Toggle("Random clothes", randomOutfits)
        .needs(needs<outfitNeeds>)
        .about("New guards wear any of the everyday clothes of their character"),
};

constexpr Item guardBehaviourItems[] = {
    Toggle("Invincible", invincible)
        .onChange(changeInvincible)
        .needs(needs<Entity::invincibleNeeds>)
        .about("Nothing hurts your bodyguards"),
    Toggle("Follow me", following)
        .onChange(changeFollowing)
        .needs(needs<Person::followNeeds>)
        .about("They walk with you; otherwise they stay where they are"),
    Choice("They attack", targets, targetNames)
        .needs(needs<fightNeeds, friendNeeds, nearbyNeeds>)
        .about("Whom they attack within 40 m, without being told"),
    Toggle("Attack my target", attackTarget)
        .needs(needs<fightNeeds, cameraRayNeeds>)
        .about("Aim at somebody with L2 and they attack too"),
    Toggle("Hold fire until I shoot", holdFire)
        .needs(needs<menu::natives::pedShooting>)
        .about("They stop again 10 seconds after your last shot"),
    Number("Stay within", chaseDistance, chaseRange, " m")
        .about("They come back when they are further away from you than this"),
    Choice("Formation", formation, formationNames).needs(needs<formationNeeds>).about("How they walk with you"),
    Number("Space between them", spacing, spacingRange, " m")
        .partOf([] { return formation != 0; })
        .about("For the formation: how far they walk from each other"),
};

constexpr Item reviveItems[] = {
    Action("Revive the dead next to me", reviveNear)
        .foundBy("ped")
        .needs(needs<Person::reviveNeeds, nearbyNeeds>)
        .about("Everybody dead within 5 m"),
};

constexpr Item guardWeaponItems[] = {
    Choice("Weapon", weapon, weaponNames).about("For new guards; the row below gives it to those you have"),
    Action("Give weapon to guards", giveWeapon)
        .needs(needs<Inventory::weaponNeeds>)
        .about("They get the weapon chosen above"),
};

constexpr Item removeGuardItems[] = {
    Number("Which guard", chosen, chosenRange)
        .shows(writeChosen)
        .about("The one with the arrow; 1 is the first one you got"),
    Action("Remove this guard", deleteOne).foundBy("delete").needs(removeNeeds).about("The one with the arrow"),
    Action("Remove all bodyguards", deleteAll).foundBy("delete").needs(removeNeeds).about("They are gone at once"),
    Action("Kill all bodyguards", killAll)
        .needs(needs<Person::healthNeeds>)
        .about("They fall down dead and stay there"),
};

constexpr Item guardsInMyCarItems[] = {
    Action("Put guards in my vehicle", takeAlong)
        .needs(needs<Person::enterNeeds, Vehicle::seatNeeds>)
        .about("They take the free seats at once"),
};

} // namespace

Weapon guardWeapon() {
    return weapons[weapon];
}

void eachGuard(void (*visit)(const Person &guard)) {
    guards.forgetGone();
    for (const Person &guard : guards) {
        visit(guard);
    }
}

int32_t guardCount() {
    guards.forgetGone();
    return guards.size();
}

int32_t bringGuards(int32_t total) {
    wanted = clamp(total - guardCount(), 0, mostGuards);
    return wanted;
}

void addGuard(const Person &person) {
    constexpr int32_t accuracy = 60;
    guards.add(person);
    if (following) {
        person.followPlayer();
    }
    makeBrave(person);
    person.setAccuracy(accuracy);
    person.setInvincible(invincible);
    arming.give(person, guardWeapon());
}

void callGuard(const Person &guard) {
    forgetOrders();
    attacking.forget(guard);
    if (following) {
        guard.followPlayer();
    }
}

Person findTarget() {
    if (!mayShoot()) {
        return {};
    }
    const Person aimed = aimedPerson();
    return aimed ? aimed : nearestTarget();
}

bool areGuardsFighting() {
    return isFighting;
}

const Feature bodyguardFeature = {
    .settings = settings,
    .init = reset,
    .frame = frame,
    .stop =
        [] {
            wanted = 0;
            guards.removeAll();
            return true;
        },
};

const Rows followerRows = followerItems;
const Rows spawnGuardRows = spawnGuardItems;
const Rows guardBehaviourRows = guardBehaviourItems;
const Rows reviveRows = reviveItems;
const Rows guardWeaponRows = guardWeaponItems;
const Rows removeGuardRows = removeGuardItems;
const Rows guardsInMyCarRows = guardsInMyCarItems;
