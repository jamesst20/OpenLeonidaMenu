#include "world/world.hpp"

using namespace ol;

namespace {

int32_t radius; /* metres */
bool vehicles;
bool people;
bool animals;
bool objects;

/* What to delete, and where. */
struct Clearing {
    float radius = 0.0F;
    bool vehicles = false;
    bool people = false;
    bool animals = false;
    bool objects = false;
    uint32_t framesLeft = 0; /* how long to look for more */
};

constexpr uint32_t clearFrames = 90;

Clearing clearing;

/* Whether the game has all the data of somebody. The others are left alone. */
bool isComplete(uintptr_t person) {
    auto *const partsOf = menu::addresses::personParts.function<uintptr_t(uint32_t number)>();
    return partsOf && partsOf(memory::read<uint32_t>(person + ol::values::entityId.get())) != 0;
}

/* What people hold stays with them, and a building without its doors would stay open. */
bool isLooseObject(const Entity &object) {
    return !object.isFromMission() && !menu::natives::entityAttached.call<bool>(object) && !isDoor(object);
}

bool isWanted(const Entity &entity, EntityKind kind) {
    if (kind == EntityKind::Object) {
        return isLooseObject(entity);
    }
    if (!entity.isStreetLife()) {
        return false;
    }
    if (kind == EntityKind::Vehicle) {
        return entity != Player::current().lastVehicle();
    }
    return (entity.asPerson().isAnimal() ? clearing.animals : clearing.people) && isComplete(entity.object());
}

void clear(EntityKind kind) {
    constexpr int32_t mostPerFrame = 6;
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
    if (clearing.objects) {
        clear(EntityKind::Object);
    }
}

void start() {
    if (!vehicles && !people && !animals && !objects) {
        showHelp("Choose what to clear first.");
        return;
    }
    clearing = {
        .radius = static_cast<float>(radius),
        .vehicles = vehicles,
        .people = people,
        .animals = animals,
        .objects = objects,
        .framesLeft = clearFrames,
    };
}

constexpr IntRange radiusRange = {.min = 10, .max = 200, .step = 10, .initial = 50};

constexpr Setting settings[] = {
    {"clear_radius", radius, radiusRange}, {"clear_vehicles", vehicles, true}, {"clear_people", people, true},
    {"clear_animals", animals, false},     {"clear_objects", objects, false},
};

constexpr const OffsetId *personNeeds = needs<Entity::removeNeeds, menu::addresses::personParts>;

constexpr Item items[] = {
    Number("Radius (m)", radius, radiusRange),
    Toggle("Vehicles", vehicles).needs(needs<Entity::removeNeeds>),
    Toggle("Peds", people).needs(personNeeds),
    Toggle("Animals", animals).needs(personNeeds),
    Toggle("Objects", objects).needs(needs<Entity::removeNeeds, menu::natives::entityAttached, doorNeeds>),
    Action("Clear area", start).needs(needs<nearbyNeeds>),
};

} // namespace

void clearStreets() {
    clearing = {.radius = 200.0F,
                .vehicles = true,
                .people = true,
                .animals = true,
                .objects = false,
                .framesLeft = clearFrames};
}

const Feature clearFeature = {.settings = settings, .frame = frame};

const Page clearPage = {.title = "Clear area", .items = items};
