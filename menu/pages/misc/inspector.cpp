#include "misc/misc.hpp"

#include "common/catalog_name.hpp"
#include "common/model_name.hpp"
#include "common/people.hpp"
#include "spooner/objects.hpp"
#include "spooner/peds.hpp"
#include "spooner/spooner.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

namespace finds {

constexpr int32_t aimed = 0;
constexpr const char *names[] = {
    "At the crosshair", "Nearest person or animal", "Nearest vehicle", "Nearest object", nullptr,
};
constexpr EntityKind kinds[] = {EntityKind::None, EntityKind::Person, EntityKind::Vehicle, EntityKind::Object};
static_assert(count(names) == count(kinds) + 1, "a kind for each name");

} // namespace finds

int32_t find;
bool isKept;
bool isOnScreen;
Entity target;

/* --- What to look at ------------------------------------------------------------------------- */

/* The rest belongs to the world, such as buildings. */
bool canUse(EntityKind kind) {
    return kind == EntityKind::Person || kind == EntityKind::Vehicle || kind == EntityKind::Object;
}

Entity findAimed() {
    constexpr float reach = 150.0F; /* metres */
    constexpr float start = 0.5F;
    const Player player = Player::current();
    const Vehicle own = player.vehicle();
    const Vec3 camera = cameraPosition();
    const Vec3 forward = cameraForward();
    RayEnd end;
    castRay(camera + (forward * start), camera + (forward * reach), RayKind::Everything,
            own ? static_cast<const Entity &>(own) : player, end);
    return end.entity != player && canUse(end.entity.kind()) ? end.entity : Entity();
}

Entity findNearest(EntityKind kind) {
    constexpr float reach = 60.0F; /* metres */
    static Entity nearest;
    static float distance;
    nearest = {};
    distance = reach;
    eachNear(kind, reach, [](const Entity &entity) {
        const float away = objectPosition(entity.object()).distance(Player::current().position());
        const bool isThere = entity.kind() != EntityKind::Person || entity.asPerson().isOut();
        if (away < distance && isThere) {
            nearest = entity;
            distance = away;
        }
    });
    return nearest;
}

void look() {
    if (!isKept || !target) {
        target = find == finds::aimed ? findAimed() : findNearest(finds::kinds[find]);
    }
}

/* --- What it is ------------------------------------------------------------------------------ */

/* Or nullptr when it is not in any of the lists. */
const char *nameOf(const Entity &entity) {
    const uint64_t model = entity.model();
    switch (entity.kind()) {
    case EntityKind::Vehicle: {
        const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(model));
        return info ? ol::nameOf(*info) : nullptr;
    }
    case EntityKind::Person:
        return nameIn(peopleGroups, model);
    default:
        return nameIn(objectGroups, model);
    }
}

const char *kindOf(const Entity &entity) {
    switch (entity.kind()) {
    case EntityKind::Vehicle:
        return "Vehicle";
    case EntityKind::Person:
        return entity.asPerson().isAnimal() ? "Animal" : "Person";
    default:
        return "Object";
    }
}

uint32_t shownFrame; /* when the page was last on the screen */

/* A row about the target, or a line when there is none. */
template <void (*write)(TextWriter &out)> constexpr Item about(const char *label) {
    return Info(label, [](TextWriter &out) {
        shownFrame = frameNumber();
        if (target) {
            write(out);
        } else {
            out.append("-");
        }
    });
}

void writeKind(TextWriter &out) {
    out.append(kindOf(target));
}

void writeName(TextWriter &out) {
    const char *const name = nameOf(target);
    if (name) {
        out.append(name);
    } else if (target.kind() != EntityKind::Object || !writeModelName(out, target)) {
        out.append("Not in the lists");
    }
}

void writeModel(TextWriter &out) {
    out.append(Hex{target.model()});
}

void writeHealth(TextWriter &out) {
    out.append(target.health());
}

void writeDistance(TextWriter &out) {
    out.appendFixed(target.distanceTo(Player::current()), 1).append(" m");
}

void writeSpeed(TextWriter &out) {
    constexpr float toKilometresPerHour = 3.6F;
    out.append(static_cast<int32_t>(target.speed() * toKilometresPerHour)).append(" km/h");
}

/* Below the crosshair. */
void showOnScreen() {
    constexpr TextBox nameBox = {.x = 1220.0F, .y = 1230.0F, .width = 1400.0F, .height = 60.0F, .align = Align::Center};
    constexpr TextBox moreBox = {.x = 1220.0F, .y = 1290.0F, .width = 1400.0F, .height = 50.0F, .align = Align::Center};
    constexpr uint32_t white = 0xFFFFFF;
    constexpr uint32_t grey = 0xC8C8C8;
    const char *const name = nameOf(target);
    const TextSpan nameSpans[] = {{.text = name ? name : kindOf(target), .size = 40, .color = white}};
    showOverlayText(nameBox, nameSpans);

    char more[96];
    TextWriter out(more);
    writeModel(out);
    out.append("   ");
    writeDistance(out);
    out.append("   health ");
    writeHealth(out);
    const TextSpan moreSpans[] = {{.text = more, .size = 30, .color = grey}};
    showOverlayText(moreBox, moreSpans);
}

void frame() {
    constexpr uint32_t pageFrames = 2;
    if (!isOnScreen && frameNumber() - shownFrame > pageFrames) {
        return;
    }
    look();
    if (isOnScreen && target) {
        showOnScreen();
    }
}

/* --- What to do with it ---------------------------------------------------------------------- */

template <void (*act)()> void withTarget() {
    look(); /* the rows above may be out of sight */
    if (target) {
        act();
    } else {
        showHelp("There is nothing to use this on.");
    }
}

void remove() {
    if (!target.remove()) {
        showHelp("The vehicle you are in stays.");
    }
}

void hold(bool on) {
    if (target.kind() == EntityKind::Person) {
        target.setFrozen(on);
    } else {
        menu::natives::entityHold.call(target, on);
    }
}

void pushAway() {
    constexpr float speed = 20.0F; /* metres per second */
    constexpr Vec3 upwards = {.z = 0.3F};
    target.push(cameraForward() + upwards, speed);
}

void copy() {
    const uint64_t model = target.model();
    switch (target.kind()) {
    case EntityKind::Vehicle:
        spawnVehicle(static_cast<VehicleModel>(model));
        break;
    case EntityKind::Person:
        spawnPed(model);
        break;
    default:
        spawnObject(model);
        break;
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"inspector_find", find, finds::names, finds::aimed},
};

constexpr auto findNeeds = listOf<nearbyNeeds, cameraRayNeeds, natives::entityHealth, natives::entityVelocity>;

constexpr Item items[] = {
    Choice("Look at", find, finds::names).needs(needs<findNeeds>),
    Toggle("Keep this one", isKept).needs(needs<findNeeds>),
    Toggle("Show on the screen", isOnScreen).needs(needs<findNeeds>),
    Section("What it is"),
    about<writeKind>("Kind").needs(needs<findNeeds>),
    about<writeName>("Name").needs(needs<findNeeds>),
    about<writeModel>("Model").needs(needs<findNeeds>),
    about<writeHealth>("Health").needs(needs<findNeeds>),
    about<writeDistance>("Distance").needs(needs<findNeeds>),
    about<writeSpeed>("Speed").needs(needs<findNeeds>),
    Section("What to do with it"),
    Action("Make a copy", withTarget<copy>).needs(needs<findNeeds, vehicleNeeds, personNeeds, propNeeds>),
    Action("Freeze", withTarget<[] { hold(true); }>)
        .needs(needs<findNeeds, menu::natives::entityHold, natives::entityFreeze>),
    Action("Let go", withTarget<[] { hold(false); }>)
        .needs(needs<findNeeds, menu::natives::entityHold, natives::entityFreeze>),
    Action("Push away", withTarget<pushAway>).needs(needs<findNeeds, natives::entitySetVelocity>),
    Action("Delete", withTarget<remove>).needs(needs<findNeeds, Entity::removeNeeds>),
};

} // namespace

const Feature inspectorFeature = {.settings = settings, .init = [] { target = {}; }, .frame = frame};

const Page inspectorPage = {.title = "Inspector Menu", .items = items};
