#include "teleport/teleport.hpp"

#include "teleport/saved_place.hpp"

#include "common/game_marks.hpp"
#include "teleport/locations.hpp"

using namespace ol;

namespace {

bool automatic;
SavedPlace savedPosition;
Vec3 lastWaypoint; /* the one the automatic teleport went to */

void toWaypoint() {
    Vec3 waypoint;
    if (findWaypoint(waypoint)) {
        Player::teleport(waypoint, Arrival::Ground);
    } else {
        showProblem("Set a waypoint on the map first.");
    }
}

void followWaypoint() {
    if (!automatic || Player::isTeleporting()) {
        return;
    }
    Vec3 waypoint;
    findWaypoint(waypoint);
    const bool isNew = waypoint.distanceSquared(lastWaypoint) > 0.0F;
    lastWaypoint = waypoint;
    if (isNew && waypoint.lengthSquared() > 0.0F) {
        Player::teleport(waypoint, Arrival::Ground);
    }
}

/* The nearest objective, unless the game leads the player to one of the others. Without any, it is the mark that the
 * game leads to, such as that of the next mission. */
GameMark findObjective() {
    const GameMarks marks;
    const GameMark followed = marks.followed();
    if (followed.style == markStyles::objective) {
        return followed;
    }
    const Vec3 center = Player::current().position();
    GameMark nearest;
    for (const GameMark &mark : marks) {
        if (mark.style == markStyles::objective &&
            (!nearest || center.distanceSquared(mark.position) < center.distanceSquared(nearest.position))) {
            nearest = mark;
        }
    }
    if (nearest) {
        return nearest;
    }
    return followed.style != markStyles::waypoint ? followed : GameMark{};
}

void toObjective() {
    if (const GameMark objective = findObjective()) {
        teleportToMark(objective.position);
    } else {
        showProblem("There is no objective on the map.");
    }
}

void goBack() {
    if (!Player::isTeleporting() && !Player::teleportBack()) {
        showProblem("You have not teleported yet.");
    }
}

void savePosition() {
    savedPosition = SavedPlace::of(Player::current().position());
    showHelp("Position saved.");
}

void toSavedPosition() {
    if (savedPosition.isEmpty()) {
        showProblem("Save a position first.");
    } else {
        Player::teleport(savedPosition.position());
    }
}

constexpr Setting settings[] = {
    {"auto_teleport", automatic, false},
    {"saved_position_x", savedPosition.x, SavedPlace::range},
    {"saved_position_y", savedPosition.y, SavedPlace::range},
    {"saved_position_z", savedPosition.z, SavedPlace::range},
};

constexpr const OffsetId *waypointNeeds = needs<Player::teleportNeeds, menu::addresses::waypoint>;

constexpr Item items[] = {
    Action("Teleport to waypoint", toWaypoint)
        .needs(waypointNeeds)
        .about("Set a waypoint on the map first; your vehicle comes with you"),
    Toggle("Auto teleport to waypoint", automatic).needs(waypointNeeds).about("Takes you there as soon as you set one"),
    Action("Teleport to objective", toObjective)
        .needs(needs<Player::teleportNeeds, menu::addresses::mapMarks, menu::addresses::mapMarkFollowed>)
        .about("Where the mission wants you, or the start of the next one"),
    Action("Teleport back", goBack)
        .needs(needs<Player::teleportNeeds>)
        .about("To where you were before the last teleport; again takes you forth"),
    Submenu("Teleport to vehicles", toVehiclesPage),
    Submenu("Movement & height", heightPage),
    Section("Locations"),
    Submenu("Places", locationsPage),
    Submenu("Strip clubs", stripClubsPage),
    Submenu("Nightclubs", nightclubsPage),
    Submenu("Inside buildings", buildingsPage)
        .about("Bases, offices, clubs and caves, also where the doors are locked"),
    Submenu("Map locations", mapLocationsPage).about("Everything the game shows on your map, with the nearest first"),
    Submenu("Secrets", secretsPage).about("Hidden things, cards, wrecks, statues and views"),
    Submenu("Hidden maps", hiddenMapsPage).about("Places that the game only shows in some missions"),
    Section("Saved position"),
    Action("Save current position", savePosition)
        .about("One place for in between; there are more under Saved locations"),
    Action("Teleport to saved position", toSavedPosition).needs(needs<Player::teleportNeeds>),
    Submenu("Saved locations", placesPage),
};

} // namespace

bool findWaypoint(Vec3 &out) {
    out = {};
    const uintptr_t waypoint = memory::readPointer(menu::addresses::waypoint.get());
    if (!waypoint || memory::read<uint8_t>(waypoint + menu::values::waypointHidden.get()) != 0) {
        return false;
    }
    const uintptr_t position = waypoint + menu::values::waypointPosition.get();
    out.x = memory::read<float>(position);
    out.y = memory::read<float>(position + sizeof(float));
    return out.x != 0.0F || out.y != 0.0F;
}

bool teleportToMark(const Vec3 &position) {
    constexpr float middle = 1.0F; /* of the player, above the ground */
    if (position.z <= 0.0F) {
        return Player::teleport(position, Arrival::Ground);
    }
    return Player::teleport(position + Vec3{.z = middle});
}

const Feature teleportFeature = {.settings = settings, .frame = followWaypoint};

const Page teleportPage = {.title = "Teleport", .items = items};
