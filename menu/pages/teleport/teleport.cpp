#include "teleport/teleport.hpp"

#include "common/common.hpp"
#include "teleport/place_list.hpp"

using namespace ol;

namespace {

int32_t arrival;
constexpr int32_t exactPlace = 0;
constexpr int32_t groundThere = 1;
constexpr const char *arrivalNames[] = {"At the exact place", "On the ground there", "On top, such as a roof", nullptr};

void go(const Vec3 &place, Arrival how) {
    if (!Player::teleport(place, how)) {
        showHelp("Still on the way to the last place.");
    }
}

constexpr float noHeight = -1000.0F;

/* The height of the nearest place that has one. Nine of ten are right within 21 m, which is enough to load the world. */
float guessHeight(const Vec3 &spot) {
    float height = 0.0F;
    float nearest = 1e12F;
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                const Vec3 other = spotOf(entry);
                const float x = other.x - spot.x;
                const float y = other.y - spot.y;
                const float distance = (x * x) + (y * y);
                if (other.z > noHeight && distance < nearest) {
                    nearest = distance;
                    height = other.z;
                }
            }
        }
    }
    return height;
}

/* The marks for these can be in the middle of a building, and they have to be seen from outside. */
bool isSeenFromOutside(const CatalogEntry &entry) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            const bool isHere = &entry >= group.entries.begin() && &entry < group.entries.end();
            if (isHere) {
                return sameText(group.name, "Landmarks") || sameText(group.name, "Landmarks and Places") ||
                       sameText(group.name, "Sculptures and Statues");
            }
        }
    }
    return false;
}

void goTo(const CatalogEntry &entry) {
    constexpr Vec3 standing = {.z = 1.0F};
    Vec3 spot = spotOf(entry);
    const bool isExact = arrival == exactPlace && spot.z > noHeight;
    if (spot.z <= noHeight) {
        spot.z = guessHeight(spot);
    }
    const bool isBeside = arrival == groundThere || (arrival == exactPlace && isSeenFromOutside(entry));
    go(spot + standing, isExact ? Arrival::OnFloor : isBeside ? Arrival::Beside : Arrival::Ground);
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
    constexpr float edge = 20'000.0F; /* far outside the map */
    if (!menu::natives::waypointIsSet.call<bool>()) {
        showHelp("Set a waypoint on the map first.");
        return;
    }
    const auto place = menu::natives::waypointPlace.call<Vec3>(); /* only x and y */
    const bool isOnMap = place.x > -edge && place.x < edge && place.y > -edge && place.y < edge; /* not for a NaN */
    if (!isOnMap || (place.x == 0.0F && place.y == 0.0F)) {
        showHelp("The game did not say where the waypoint is.");
        return;
    }
    go({.x = place.x, .y = place.y, .z = guessHeight(place)}, Arrival::Ground);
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
        .about("Set one on the map first. In a vehicle, it comes along.")
        .needs(needs<Player::teleportNeeds, menu::natives::waypointIsSet, menu::natives::waypointPlace>),
    Submenu("Places and collectibles", placesPage).icon(icons::raceFlag),
    Choice("Arrive", arrival, arrivalNames).about("Try the ground when a place inside a building does not work. It ends next to a building, and landmarks always do unless you choose the top."),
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
