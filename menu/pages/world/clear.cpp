#include "common/entity_data.hpp"
#include "common/fight.hpp"
#include "common/people.hpp"
#include "misc/mission_control.hpp"
#include "self/self.hpp"
#include "world/world.hpp"

using namespace ol;

namespace {

int32_t radius; /* metres */
bool vehicles;
bool people;
bool scriptedPeople;
bool animals;
bool objects;

/* What to delete, and where. */
struct Clearing {
    float radius = 0.0F;
    bool vehicles = false;
    bool people = false;
    bool scriptedPeople = false;
    bool animals = false;
    uint32_t framesLeft = 0; /* how long to look for more traffic and people */
    uint32_t nextObject = 0; /* in the list of objects */
    bool isClearingObjects = false;
};

constexpr uint32_t clearFrames = 90;

Clearing clearing;

/* Whether the game has all the data of somebody. The others are left alone. */
bool isComplete(uintptr_t person) {
    auto *const partsOf = menu::addresses::personParts.function<uintptr_t(uint32_t number)>();
    return partsOf && partsOf(memory::read<uint32_t>(person + ol::values::entityId.get())) != 0;
}

/* What people hold stays with them, and a building without its doors would stay open. */
bool isLooseObject(uintptr_t object) {
    return !isFromMission(object) && !isAttached(object) && !isDoor(object);
}

/* Bodyguards, the partner, the body that waits for the player, and whom the story still needs. */
bool belongsToPlayer(const Person &person) {
    return groupOf(person) == PersonGroup::Player || person == menu::natives::partnerPed.call<Person>() ||
           person == ownBody() || isFromStory(person.model());
}

/* Those that a script put there, such as the guards of a bank. */
bool isWantedFromScript(const Person &person) {
    return clearing.scriptedPeople && person.isFromMission() && !belongsToPlayer(person) && !isInMission();
}

bool isWantedPerson(const Person &person) {
    if (!isComplete(person.object())) {
        return false;
    }
    if (person.isAnimal()) {
        return clearing.animals && person.isStreetLife();
    }
    return person.isStreetLife() ? clearing.people : isWantedFromScript(person);
}

bool isWanted(const Entity &entity, EntityKind kind) {
    if (kind == EntityKind::Person) {
        return isWantedPerson(entity.asPerson());
    }
    return entity.isStreetLife() && entity != Player::current().lastVehicle();
}

constexpr int32_t mostPerFrame = 6;

/* An area has hundreds of objects, so this goes through their list over several frames. */
void clearObjects() {
    const Vec3 center = Player::current().position();
    const EntityList list(EntityKind::Object);
    int32_t left = mostPerFrame;
    for (; clearing.nextObject < list.size() && left > 0; clearing.nextObject++) {
        const uintptr_t object = list.at(clearing.nextObject);
        if (!object || isRemoved(object) || objectPosition(object).distance(center) > clearing.radius) {
            continue;
        }
        if (isLooseObject(object) && removeObject(object)) {
            left--;
        }
    }
    clearing.isClearingObjects = clearing.nextObject < list.size();
}

void clear(EntityKind kind) {
    const Vec3 center = Player::current().position();
    int32_t left = mostPerFrame;
    for (const uintptr_t object : EntityList(kind)) {
        if (left == 0) {
            return;
        }
        if (objectPosition(object).distance(center) > clearing.radius) {
            continue;
        }
        const Entity entity = Entity::of(object);
        if (isWanted(entity, kind) && entity.remove()) {
            left--;
        }
    }
}

void frame() {
    if (clearing.isClearingObjects) {
        clearObjects();
    }
    if (clearing.framesLeft == 0) {
        return;
    }
    clearing.framesLeft--;
    if (clearing.vehicles) {
        clear(EntityKind::Vehicle);
    }
    if (clearing.people || clearing.animals) {
        clear(EntityKind::Person);
    }
}

void start() {
    if (!vehicles && !people && !animals && !objects) {
        showProblem("Choose what to clear first.");
        return;
    }
    clearing = {
        .radius = static_cast<float>(radius),
        .vehicles = vehicles,
        .people = people,
        .scriptedPeople = people && scriptedPeople,
        .animals = animals,
        .framesLeft = clearFrames,
        .isClearingObjects = objects,
    };
}

constexpr IntRange radiusRange = {.min = 10, .max = 200, .step = 10, .initial = 50};

constexpr Setting settings[] = {
    {"clear_radius", radius, radiusRange}, {"clear_vehicles", vehicles, true},
    {"clear_people", people, true},        {"clear_scripted_people", scriptedPeople, false},
    {"clear_animals", animals, false},     {"clear_objects", objects, false},
};

constexpr const OffsetId *personNeeds = needs<Entity::removeNeeds, menu::addresses::personParts>;

constexpr Item items[] = {
    Number("How far", radius, radiusRange, " m").about("Clears everything up to this far from you"),
    Toggle("Vehicles", vehicles)
        .foundBy("cars")
        .needs(needs<Entity::removeNeeds>)
        .about("Clear the area takes away vehicles, but not your own"),
    Toggle("People", people)
        .needs(personNeeds)
        .about("Clear the area takes away people, but not those that a script made"),
    Toggle("Include scripted people", scriptedPeople)
        .partOf(people)
        .foundBy("guards bank")
        .needs(needs<Entity::removeNeeds, menu::addresses::personParts, menu::natives::pedGroup,
                     menu::natives::partnerPed, scriptDataNeeds>)
        .about("Also those a script made, such as bank guards; not your bodyguards, nor in missions"),
    Toggle("Animals", animals).needs(personNeeds).about("Clear the area takes away animals too"),
    Toggle("Objects", objects)
        .needs(needs<Entity::removeNeeds, menu::addresses::entityAttachment, doorNeeds>)
        .about("Things on the street; doors and what belongs to a mission stay"),
    Action("Clear the area now", start).needs(needs<nearbyNeeds>).about("Takes away what is switched on above"),
};

} // namespace

void clearStreets() {
    clearing = {
        .radius = 200.0F,
        .vehicles = true,
        .people = true,
        .animals = true,
        .framesLeft = clearFrames,
    };
}

const Feature clearFeature = {.settings = settings, .frame = frame};

const Page clearPage = {.title = "Clear the area", .items = items};
