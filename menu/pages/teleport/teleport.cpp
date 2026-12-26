#include "teleport/teleport.hpp"

#include "common/common.hpp"
#include "teleport/place_list.hpp"

using namespace ol;

namespace {

int32_t arrival;
constexpr const char *arrivalNames[] = {"At the exact place", "On the ground there", nullptr};

void go(const Vec3 &place, Arrival how) {
    if (!Player::teleport(place, how)) {
        showHelp("Still on the way to the last place.");
    }
}

void goTo(const CatalogEntry &entry) {
    constexpr float noHeight = -1000.0F;
    constexpr Vec3 standing = {.z = 1.0F};
    const Vec3 spot = spotOf(entry);
    const bool isExact = arrival == 0 && spot.z > noHeight;
    go(spot + standing, isExact ? Arrival::OnFloor : Arrival::Ground);
}

/* --- Bookmarks --------------------------------------------------------------------------------- */

constexpr int32_t slots = 5;
constexpr const char *slotNames[] = {"1", "2", "3", "4", "5", nullptr};
int32_t slot;
uint32_t bookmarks[slots * 3]; /* the bits of x, y and z, which the settings can keep; zeros are empty */

void saveBookmark() {
    const Vec3 place = Player::current().position();
    const float numbers[] = {place.x, place.y, place.z};
    for (int32_t i = 0; i < 3; i++) {
        bookmarks[(slot * 3) + i] = __builtin_bit_cast(uint32_t, numbers[i]);
    }
    showHelp("Place saved.");
}

bool readBookmark(Vec3 &out) {
    const uint32_t *const bits = &bookmarks[slot * 3];
    out = {.x = __builtin_bit_cast(float, bits[0]),
           .y = __builtin_bit_cast(float, bits[1]),
           .z = __builtin_bit_cast(float, bits[2])};
    return (bits[0] | bits[1] | bits[2]) != 0;
}

void useBookmark() {
    Vec3 place;
    if (readBookmark(place)) {
        go(place, Arrival::Exact);
    } else {
        showHelp("Nothing is saved here yet.");
    }
}

void writeBookmark(TextWriter &out) {
    Vec3 place;
    if (readBookmark(place)) {
        out.appendFixed(place.x, 0).append(", ").appendFixed(place.y, 0);
    } else {
        out.append("Empty");
    }
}

/* --- Nearby ------------------------------------------------------------------------------------ */

void goToWaypoint() {
    const uintptr_t mark = memory::readPointer(menu::addresses::waypoint.get());
    if (!mark || memory::read<uint8_t>(mark + menu::values::waypointHidden.get()) != 0) {
        showHelp("Set a waypoint on the map first.");
        return;
    }
    const auto place = memory::read<Vec3>(mark + menu::values::waypointPlace.get());
    go({.x = place.x, .y = place.y}, Arrival::Ground);
}

void goAhead() {
    constexpr float distance = 25.0F;
    const Player player = Player::current();
    go(alongGround(player.position(), player.forward().horizontal().normalized() * distance) + Vec3{.z = 1.0F},
       Arrival::Exact);
}

void goUp() {
    constexpr float distance = 50.0F;
    const Player player = Player::current();
    const Vehicle vehicle = player.vehicle();
    const Entity moved = vehicle ? Entity(vehicle) : Entity(player);
    moved.setPosition(moved.position() + Vec3{.z = distance});
}

void goToLastVehicle() {
    const Player player = Player::current();
    const Vehicle vehicle = player.lastVehicle();
    if (!vehicle) {
        showHelp("You have not used a vehicle yet, or it is gone.");
    } else if (vehicle.isSeatFree(seats::driver)) {
        player.enter(vehicle);
    } else {
        go(vehicle.position() + Vec3{.z = 2.0F}, Arrival::OnFloor);
    }
}

void writePosition(TextWriter &out) {
    const Vec3 place = Player::current().position();
    out.appendFixed(place.x, 1).append(", ").appendFixed(place.y, 1).append(", ").appendFixed(place.z, 1);
}

/* --- The pages --------------------------------------------------------------------------------- */

/* These pages stay as they are once they are made, so a search from any of them finds the places below it. */
constexpr int32_t mostSections = 12;
constexpr int32_t mostLists = 200;
Catalog catalogs[mostSections];
Page sectionPages[mostSections];
Item sectionItems[mostSections];
Page listPages[mostLists];
Item listItems[mostLists];
char listLabels[mostLists][64];
int32_t sectionOf[mostLists];

void openList(const Page &page) {
    const auto list = static_cast<int32_t>(&page - listPages);
    const int32_t section = sectionOf[list];
    const auto first = static_cast<int32_t>(sectionPages[section].items.begin() - listItems);
    catalogs[section].openGroup(listPages[list], list - first);
}

extern Page placesPage;

void openPlaces(const Page & /*page*/) {
    int32_t sections = 0;
    int32_t lists = 0;
    for (const PlaceSection &section : placeSections) {
        if (sections == mostSections || lists + section.groups.size() > mostLists) {
            break;
        }
        catalogs[sections] = {.groups = section.groups, .choose = goTo, .needs = needs<Player::teleportNeeds>};
        const int32_t first = lists;
        for (const CatalogGroup &group : section.groups) {
            TextWriter(listLabels[lists]).append(group.name, " (", group.entries.size(), ")");
            sectionOf[lists] = sections;
            listPages[lists] = {.title = group.name, .opened = openList, .keepsRows = true};
            listItems[lists] = Submenu(listLabels[lists], listPages[lists]).icon(group.icon);
            lists++;
        }
        sectionPages[sections] = {.title = section.name, .items = {&listItems[first], lists - first}};
        sectionItems[sections] = Submenu(section.name, sectionPages[sections]).icon(section.icon);
        sections++;
    }
    placesPage.items = {sectionItems, sections};
}

Page placesPage = {.title = "Places and collectibles", .opened = openPlaces, .keepsRows = true};

constexpr Setting settings[] = {
    {"teleport_arrival", arrival, arrivalNames, 0},
    {"teleport_slot", slot, slotNames, 0},
    {"teleport_bookmarks", bookmarks},
};

constexpr Item items[] = {
    Action("To the waypoint", goToWaypoint)
        .icon(icons::pin)
        .about("Grey when the menu does not know where your game version keeps the waypoint.")
        .needs(needs<Player::teleportNeeds, menu::addresses::waypoint>),
    Submenu("Places and collectibles", placesPage).icon(icons::raceFlag),
    Choice("Arrive", arrival, arrivalNames).about("Try the ground when a place inside a building does not work."),
    Section("Nearby"),
    Action("25 m ahead", goAhead).needs(needs<Player::teleportNeeds>),
    Action("50 m up", goUp).needs(needs<natives::entityMove>),
    Action("To my last vehicle", goToLastVehicle).needs(needs<Player::teleportNeeds, Person::enterNeeds>),
    Section("My places"),
    Choice("Place", slot, slotNames).withoutPosition(),
    Info("Saved", writeBookmark),
    Action("Save where I am", saveBookmark),
    Action("Go there", useBookmark).needs(needs<Player::teleportNeeds>),
    Section("Position"),
    Info("Now", writePosition),
};

} // namespace

const Feature teleportFeature = {.settings = settings};

const Page teleportPage = {.title = "Teleport", .items = items};
