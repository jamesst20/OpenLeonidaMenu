#include "misc/misc.hpp"

#include "common/arrow.hpp"
#include "common/entity_name.hpp"
#include "misc/nearby_pages.hpp"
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
    static uintptr_t nearest;
    static float distance;
    nearest = 0;
    distance = reach;
    eachObjectNear(kind, reach, [](uintptr_t object) {
        const float away = objectPosition(object).distance(Player::current().position());
        if (away >= distance) {
            return;
        }
        const Person person = finds::kinds[find] == EntityKind::Person ? Entity::of(object).asPerson() : Person();
        if (!person || person.isOut()) {
            nearest = object;
            distance = away;
        }
    });
    return Entity::of(nearest);
}

void look() {
    if (!isKept || !target) {
        target = find == finds::aimed ? findAimed() : findNearest(finds::kinds[find]);
    }
}

/* --- What it is ------------------------------------------------------------------------------ */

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
    out.append(MenuText{kindOf(target)});
}

void writeName(TextWriter &out) {
    const char *const name = listedName(target);
    if (name) {
        out.append(name);
    } else if (target.kind() != EntityKind::Object || !writeModelName(out, target.object())) {
        out.write("Not in the lists");
    }
}

void writeModel(TextWriter &out) {
    out.append(Hex{target.model()});
}

void writeHealth(TextWriter &out) {
    out.append(target.health());
}

void writeDistance(TextWriter &out) {
    out.appendFixed(target.distanceTo(Player::current()), 1).append(MenuText{" m"});
}

void writeSpeed(TextWriter &out) {
    constexpr float toKilometresPerHour = 3.6F;
    out.append(static_cast<int32_t>(target.speed() * toKilometresPerHour)).append(MenuText{" km/h"});
}

/* Below the crosshair. */
void showOnScreen() {
    constexpr TextBox nameBox = {.x = 1220.0F, .y = 1230.0F, .width = 1400.0F, .height = 60.0F, .align = Align::Center};
    constexpr TextBox moreBox = {.x = 1220.0F, .y = 1290.0F, .width = 1400.0F, .height = 50.0F, .align = Align::Center};
    constexpr uint32_t white = 0xFFFFFF;
    constexpr uint32_t grey = 0xC8C8C8;
    const char *const name = listedName(target);
    const TextSpan nameSpans[] = {{.text = name ? name : shownText(kindOf(target)), .size = 40, .color = white}};
    showOverlayText(nameBox, nameSpans);

    char more[96];
    ShownWriter out(more);
    writeModel(out);
    out.append("   ");
    writeDistance(out);
    out.write("   health ");
    writeHealth(out);
    const TextSpan moreSpans[] = {{.text = more, .size = 30, .color = grey}};
    showOverlayText(moreBox, moreSpans);
}

void frame() {
    constexpr uint32_t pageFrames = 2;
    const bool isPageShown = frameNumber() - shownFrame <= pageFrames;
    if (!isOnScreen && !isPageShown) {
        return;
    }
    look();
    if (isPageShown) {
        showArrow(target);
    }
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
        showProblem("There is nothing to use this on.");
    }
}

void remove() {
    if (!target.remove()) {
        showProblem("The vehicle you are in stays.");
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
    Choice("Look at", find, finds::names).needs(needs<findNeeds>).about("What the rows below are about"),
    Toggle("Keep this one", isKept).needs(needs<findNeeds>).about("Stays with it when you look at something else"),
    Toggle("Show on the screen", isOnScreen)
        .needs(needs<findNeeds>)
        .about("Also shows it below the crosshair while the menu is closed"),
    Section("What it is"),
    about<writeKind>("Kind").needs(needs<findNeeds>).about("Whether it is a person, an animal, a vehicle or an object"),
    about<writeName>("Name").needs(needs<findNeeds>),
    about<writeModel>("Model").needs(needs<findNeeds>).about("The number by which the game knows it"),
    about<writeHealth>("Health").needs(needs<findNeeds>),
    about<writeDistance>("Distance").needs(needs<findNeeds>),
    about<writeSpeed>("Speed").needs(needs<findNeeds>),
    Section("What to do with it"),
    Action("Make a copy", withTarget<copy>)
        .needs(needs<findNeeds, vehicleNeeds, personNeeds, propNeeds>)
        .about("Puts the same one in front of you"),
    Action("Freeze", withTarget<[] { hold(true); }>)
        .needs(needs<findNeeds, menu::natives::entityHold, natives::entityFreeze>)
        .about("It cannot move until you choose Let go"),
    Action("Let go", withTarget<[] { hold(false); }>)
        .needs(needs<findNeeds, menu::natives::entityHold, natives::entityFreeze>)
        .about("It can move again after Freeze"),
    Action("Push away", withTarget<pushAway>)
        .needs(needs<findNeeds, natives::entitySetVelocity>)
        .about("It flies away from you"),
    Action("Remove", withTarget<remove>)
        .needs(needs<findNeeds, Entity::removeNeeds>)
        .about("It is gone at once; not the vehicle you are in"),
};

} // namespace

Entity inspectedEntity() {
    return target;
}

const Feature inspectorFeature = {.settings = settings, .init = [] { target = {}; }, .frame = frame};

const Page inspectorPage = {.title = "What I look at", .items = items};
