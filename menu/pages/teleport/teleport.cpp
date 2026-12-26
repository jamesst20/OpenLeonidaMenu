#include "teleport/teleport.hpp"

#include "common/common.hpp"
#include "teleport/place_list.hpp"
#include "teleport/scan_list.hpp"

using namespace ol;

namespace {

int32_t arrival;
constexpr int32_t exactPlace = 0;
constexpr int32_t groundThere = 1;
constexpr int32_t onTop = 2;
constexpr const char *arrivalNames[] = {"Where it fits best", "On the ground there", "On top, such as a roof", nullptr};

bool go(const Vec3 &place, Arrival how, Floor floor = Floor::Street) {
    const bool goes = Player::teleport(place, how, floor);
    if (!goes) {
        showHelp("Still on the way to the last place.");
    }
    return goes;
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

/* What is at a place, which decides where to stand. */
enum class Kind : uint8_t {
    Scan,     /* looked at from some metres away */
    Wall,     /* the same, but also in a street next to a house */
    Item,     /* something on a floor */
    Building, /* seen from its street */
    High,     /* on top */
};

struct KindOfList {
    const char *name; /* of a section or of a list in it, which counts more */
    Kind kind;
};

constexpr KindOfList kindsOfLists[] = {
    {"Landmarks", Kind::Scan},
    {"Curiosities", Kind::Scan},
    {"Sculptures and Statues", Kind::Scan},
    {"Landmarks and Places", Kind::Scan},
    {"Street Art", Kind::Wall},
    {"Billboards and Murals", Kind::Wall},
    {"No Flusher Tags", Kind::Wall},
    {"Viewpoints", Kind::High},
    {"Base Jumps", Kind::High},
    {"Parachutes", Kind::High},
    {"Knife Flights", Kind::High},
    {"Under the Bridge Flights", Kind::High},
    {"Helipads", Kind::High},
    {"Banks", Kind::Building},
    {"Payday Loans", Kind::Building},
    {"Jewelry Stores", Kind::Building},
    {"Pawn Shops", Kind::Building},
    {"Shops and Garages", Kind::Building},
    {"Food and Drink", Kind::Building},
    {"World and Places", Kind::Building},
};

Kind kindOf(const CatalogEntry &entry) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            if (&entry < group.entries.begin() || &entry >= group.entries.end()) {
                continue;
            }
            const char *const names[] = {group.name, section.name};
            for (const char *name : names) {
                for (const KindOfList &list : kindsOfLists) {
                    if (sameText(name, list.name)) {
                        return list.kind;
                    }
                }
            }
        }
    }
    return Kind::Item;
}

Arrival arrivalFor(Kind kind, bool hasHeight) {
    const bool isSeen = kind == Kind::Scan || kind == Kind::Wall;
    if (arrival == onTop || (!hasHeight && kind == Kind::High)) {
        return Arrival::Ground;
    }
    if (arrival == groundThere) {
        return isSeen ? Arrival::View : Arrival::Beside;
    }
    if (hasHeight) {
        return isSeen ? Arrival::ViewOnFloor : Arrival::OnFloor;
    }
    return kind == Kind::Scan   ? Arrival::View
           : kind == Kind::Item ? Arrival::Inside
                                : Arrival::Beside;
}

constexpr Vec3 standing = {.z = 1.0F};
constexpr int32_t mostLists = 200;

/* The list that was used last, and the place in each of them. Both from 1; 0 before the first one. */
uint32_t tourList[1];
uint32_t tourNow[mostLists];

/* The lists of all sections, counted from 0. */
const CatalogGroup *listAt(int32_t index) {
    for (const PlaceSection &section : placeSections) {
        if (index >= 0 && index < section.groups.size()) {
            return &section.groups[index];
        }
        index -= section.groups.size();
    }
    return nullptr;
}

void rememberPlace(const CatalogEntry &entry) {
    const CatalogGroup *group = nullptr;
    for (int32_t i = 0; i < mostLists && (group = listAt(i)) != nullptr; i++) {
        if (&entry >= group->entries.begin() && &entry < group->entries.end()) {
            tourList[0] = static_cast<uint32_t>(i) + 1;
            tourNow[i] = static_cast<uint32_t>(&entry - group->entries.begin()) + 1;
            return;
        }
    }
}

const ScanTarget *faced; /* looked at when the player is there, or nullptr */

bool goToView(const ScanTarget &target) {
    const bool goes = go(target.view + standing, Arrival::OnFloor);
    if (goes) {
        faced = &target;
    }
    return goes;
}

/* What the phone can scan and has a spot that was tried in the game. */
const ScanTarget *triedScan(const char *name) {
    for (const List<const ScanTarget> &list : scanLists) {
        for (const ScanTarget &target : list) {
            if (target.view.x != 0.0F && sameText(target.name, name)) {
                return &target;
            }
        }
    }
    return nullptr;
}

void goTo(const CatalogEntry &entry) {
    if (!Player::isTeleporting()) {
        rememberPlace(entry);
    }
    const Kind kind = kindOf(entry);
    const ScanTarget *const tried = kind == Kind::Scan && arrival == exactPlace ? triedScan(entry.name) : nullptr;
    if (tried != nullptr) {
        goToView(*tried);
        return;
    }
    Vec3 spot = spotOf(entry);
    const PlaceFloor floor = floorOf(entry);
    Arrival how = arrivalFor(kind, spot.z > noHeight);
    if (spot.z <= noHeight) {
        spot.z = guessHeight(spot);
    }
    if (floor == PlaceFloor::Roof && arrival == exactPlace) {
        how = Arrival::Ground;
    }
    const Floor inside = floor == PlaceFloor::Second  ? Floor::Second
                         : floor == PlaceFloor::Third ? Floor::Third
                         : floor == PlaceFloor::Top   ? Floor::Top
                         : floor == PlaceFloor::Below ? Floor::Below
                                                      : Floor::Street;
    go(spot + standing, how, inside);
}

/* --- One after the other ----------------------------------------------------------------------- */

const CatalogGroup *tourGroup() {
    const auto list = static_cast<int32_t>(tourList[0]) - 1;
    return list < mostLists ? listAt(list) : nullptr;
}

void changePlace(int32_t by) {
    const CatalogGroup *const group = tourGroup();
    if (group == nullptr) {
        showHelp("Go to any place in Places and collectibles first. Its list goes on from there.");
        return;
    }
    if (Player::isTeleporting()) {
        showHelp("Still on the way to the last place.");
        return;
    }
    const int32_t size = group->entries.size();
    const int32_t next = static_cast<int32_t>(tourNow[tourList[0] - 1]) + by;
    if (next > size) {
        showHelp("That was the last one in this list.");
        return;
    }
    goTo(group->entries[next < 1 ? 0 : next - 1]);
}

void goToNextPlace() {
    changePlace(1);
}

void goToPlaceAgain() {
    changePlace(0);
}

void goToPreviousPlace() {
    changePlace(-1);
}

void startListAgain() {
    if (tourGroup() == nullptr) {
        showHelp("Go to any place in Places and collectibles first.");
        return;
    }
    tourNow[tourList[0] - 1] = 0;
    showHelp("The next one is the first again.");
}

/* --- Collecting a list without the player ------------------------------------------------------- */

constexpr const char *buttonNames[] = {"Square", "Triangle", "Cross", "Circle", "L1", "Right on the pad", nullptr};
constexpr uint32_t pickUpButtons[] = {buttons::square, buttons::triangle, buttons::cross,
                                      buttons::circle, buttons::l1,       buttons::padRight};
int32_t pickUpButton;
constexpr const char *amountNames[] = {"3 places", "10 places", "The whole list", nullptr};
constexpr int32_t amounts[] = {3, 10, 100'000};
int32_t amount;

enum class Step : uint8_t { Off, Closing, Travel, Arrive, Press, Pause };

struct Collector {
    Step step = Step::Off;
    int32_t frames = 0; /* in this step; those in which the player is in control */
    int32_t tries = 0;
    int32_t visited = 0;
    int32_t missed = 0;
} collector;

void setStep(Step step) {
    collector.step = step;
    collector.frames = 0;
}

/* Whether the things in it lie around and can be picked up. */
bool canCollect(const CatalogGroup &group) {
    constexpr const char *sectionsWithThings[] = {"Collecting", "Collectible Cards", "Loot and Weapons"};
    constexpr const char *others[] = {"Found Vehicles",  "Standout Vehicles", "Shipwrecks",
                                      "Cemeteries",      "Easter Eggs",       "Playlists",
                                      "Meditation Spots"};
    for (const char *name : others) {
        if (sameText(group.name, name)) {
            return false;
        }
    }
    for (const PlaceSection &section : placeSections) {
        bool isIn = false;
        for (const char *name : sectionsWithThings) {
            isIn = isIn || sameText(section.name, name);
        }
        if (isIn && &group >= section.groups.begin() && &group < section.groups.end()) {
            return group.entries.size() > 0 && kindOf(group.entries[0]) == Kind::Item;
        }
    }
    return false;
}

void stopCollecting(const char *why) {
    char text[160];
    TextWriter(text).append(why, " Went to ", collector.visited).append(", could not reach ", collector.missed).append(".");
    showHelp(text);
    log(text);
    collector = {};
}

void collectList() {
    const CatalogGroup *const group = tourGroup();
    if (collector.step != Step::Off) {
        stopCollecting("Stopped.");
        return;
    }
    if (group == nullptr) {
        showHelp("Go to any place in Places and collectibles first. Its list is the one that is collected.");
        return;
    }
    if (!canCollect(*group)) {
        showHelp("There is nothing to pick up in this list. Choose one such as Cocaine Flamingos.");
        return;
    }
    if (static_cast<int32_t>(tourNow[tourList[0] - 1]) >= group->entries.size()) {
        showHelp("You are at the end of this list. Choose Start this list again first.");
        return;
    }
    collector = {};
    setStep(Step::Closing);
    showHelp("Close the menu to start. Any button stops it.");
}

/* One metre next to the thing and looking at it, for when it cannot be picked up from where the player landed. */
void stepAside(const Vec3 &spot, int32_t tries) {
    const Vec3 way = tries % 2 == 0 ? Vec3{.x = 1.0F} : Vec3{.y = -1.0F};
    const Player player = Player::current();
    const Vec3 from = {.x = spot.x, .y = spot.y, .z = player.position().z};
    player.setPosition(from + way);
    player.turnTo(way * -1.0F);
}

void collect() {
    constexpr int32_t second = 30;
    constexpr int32_t loading = 2 * second; /* for the thing to appear */
    constexpr int32_t holding = second;
    constexpr int32_t pressing = 2 * second; /* with the time after it */
    constexpr int32_t mostTries = 3;
    constexpr float reach = 15.0F;
    if (collector.step == Step::Off) {
        return;
    }
    const CatalogGroup *const group = tourGroup();
    const Player player = Player::current();
    if (group == nullptr || !player.isAlive()) {
        stopCollecting("Stopped.");
        return;
    }
    if (isMenuOpen()) {
        if (collector.step != Step::Closing) {
            stopCollecting("Stopped.");
        }
        return;
    }
    collector.frames++;
    if (collector.step == Step::Closing) {
        if (collector.frames > second && padInput().held == 0) {
            setStep(Step::Travel);
        }
        return;
    }
    if (padInput().pressed != 0) {
        stopCollecting("Stopped.");
        return;
    }
    if (Player::isTeleporting()) {
        collector.frames = 0;
        return;
    }
    const auto now = static_cast<int32_t>(tourNow[tourList[0] - 1]);
    const Vec3 spot = group->entries.contains(now - 1) ? spotOf(group->entries[now - 1]) : Vec3{};
    switch (collector.step) {
    case Step::Travel:
        if (now >= group->entries.size() || collector.visited + collector.missed >= amounts[amount]) {
            stopCollecting(now >= group->entries.size() ? "The list is done." : "Done.");
        } else if (player.vehicle()) {
            stopCollecting("Get out of the vehicle first.");
        } else {
            goTo(group->entries[now]);
            collector.tries = 0;
            setStep(Step::Arrive);
        }
        break;
    case Step::Arrive:
        if (collector.frames < loading) {
            break;
        }
        if ((player.position() - spot).horizontalLength() > reach) {
            collector.missed++;
            setStep(Step::Pause);
        } else {
            setStep(Step::Press);
        }
        break;
    case Step::Press:
        if (collector.frames <= holding) {
            pretendButtons(pickUpButtons[pickUpButton]);
        } else if (collector.frames > pressing) {
            collector.tries++;
            if (collector.tries < mostTries) {
                stepAside(spot, collector.tries);
                setStep(Step::Press);
            } else {
                collector.visited++;
                setStep(Step::Pause);
            }
        }
        break;
    case Step::Pause:
        if (collector.frames > second) {
            setStep(Step::Travel);
        }
        break;
    case Step::Off:
    case Step::Closing:
        break;
    }
}

void writeTourList(TextWriter &out) {
    const CatalogGroup *const group = tourGroup();
    out.append(group == nullptr ? "None yet" : group->name);
}

void writeTourPlace(TextWriter &out) {
    const CatalogGroup *const group = tourGroup();
    if (group == nullptr) {
        out.append("-");
        return;
    }
    const auto now = static_cast<int32_t>(tourNow[tourList[0] - 1]);
    out.append(now).append(" of ", group->entries.size());
    if (group->entries.contains(now - 1)) {
        out.append(": ", group->entries[now - 1].name);
    }
}

constexpr int32_t scanKinds = 3;
constexpr const char *scanNames[] = {"Landmarks", "Curiosities", "Sculptures", nullptr};
int32_t scanKind;
uint32_t scanNow[scanKinds]; /* from 1; 0 before the first one */
uint32_t hintAt;             /* the frame for it, or 0 */

const ScanTarget *scanTarget() {
    const List<const ScanTarget> &list = scanLists[scanKind];
    const auto index = static_cast<int32_t>(scanNow[scanKind]) - 1;
    return list.contains(index) ? &list[index] : nullptr;
}

void goToScan() {
    const ScanTarget *const target = scanTarget();
    if (target == nullptr) {
        showHelp("Choose the next one first.");
        return;
    }
    Vec3 place = {.x = target->x, .y = target->y};
    place.z = guessHeight(place) + standing.z;
    const bool goes = target->view.x != 0.0F ? goToView(*target)
                                             : go(place, target->isInside ? Arrival::Inside : Arrival::View);
    if (goes) {
        hintAt = frameNumber() | 1U;
    }
}

void changeScan(int32_t by) {
    const int32_t size = scanLists[scanKind].size();
    const int32_t next = static_cast<int32_t>(scanNow[scanKind]) + by;
    if (Player::isTeleporting()) {
        showHelp("Still on the way to the last place.");
        return;
    }
    if (next > size) {
        showHelp("That was the last one. Choose the previous one to go back.");
        return;
    }
    scanNow[scanKind] = static_cast<uint32_t>(next < 1 ? 1 : next);
    goToScan();
}

void goToNextScan() {
    changeScan(1);
}

void goToPreviousScan() {
    changeScan(-1);
}

void startScansAgain() {
    scanNow[scanKind] = 0;
    showHelp("The next one is the first again.");
}

void writeScan(TextWriter &out) {
    const ScanTarget *const target = scanTarget();
    out.append(static_cast<int32_t>(scanNow[scanKind])).append(" of ", scanLists[scanKind].size());
    if (target != nullptr) {
        out.append(": ", target->name);
    }
}

/* What to point the phone at, some seconds after the message about where it is. */
void frame() {
    constexpr uint32_t pause = 120;
    collect();
    if (faced != nullptr && !Player::isTeleporting()) {
        const Player player = Player::current();
        if (!player.vehicle()) {
            player.turnTo(Vec3{.x = faced->x, .y = faced->y} - player.position());
        }
        faced = nullptr;
    }
    if (hintAt == 0) {
        return;
    }
    if (Player::isTeleporting()) {
        hintAt = frameNumber() | 1U;
    } else if (frameNumber() - hintAt > pause) {
        hintAt = 0;
        const ScanTarget *const target = scanTarget();
        if (target != nullptr) {
            char text[160];
            TextWriter(text).append(target->name, ": scan ", target->what, ".");
            showHelp(text);
        }
    }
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
    {"teleport_scan_kind", scanKind, scanNames, 0},
    {"teleport_scans", scanNow},
    {"teleport_pick_up_button", pickUpButton, buttonNames, 0},
    {"teleport_collect_amount", amount, amountNames, 0},
    {"teleport_list", tourList},
    {"teleport_list_places", tourNow},
    {"teleport_slot", slot, slotNames, 0},
    {"teleport_bookmarks", bookmarks},
};

constexpr Item items[] = {
    Action("To the waypoint", goToWaypoint)
        .icon(icons::pin)
        .about("Set one on the map first. In a vehicle, it comes along.")
        .needs(needs<Player::teleportNeeds, menu::natives::waypointIsSet, menu::natives::waypointPlace>),
    Submenu("Places and collectibles", placesPage).icon(icons::raceFlag),
    Choice("Arrive", arrival, arrivalNames).about("It puts you on the right floor, or in front of what there is to see. Try the others when it does not work."),
    Section("Go through a list"),
    Info("List", writeTourList),
    Info("Reached", writeTourPlace),
    Action("Next place", goToNextPlace)
        .about("Goes on in the list of the last place you chose. Pick up or scan what is there, then come back for the next one.")
        .needs(needs<Player::teleportNeeds>),
    Action("This place again", goToPlaceAgain).needs(needs<Player::teleportNeeds>),
    Action("Previous place", goToPreviousPlace).needs(needs<Player::teleportNeeds>),
    Action("Start this list again", startListAgain),
    Section("Collect a list by itself"),
    Action("Start or stop collecting", collectList)
        .about("Goes on in the list above, picks up each thing with the button below, and goes to the next. The game counts them itself.")
        .needs(needs<Player::teleportNeeds>),
    Choice("Pick-up button", pickUpButton, buttonNames).about("The one the game shows when you stand at one."),
    Choice("How many", amount, amountNames).about("Try 3 first, and save your game before."),
    Section("Scan them one by one"),
    Choice("List", scanKind, scanNames).withoutPosition(),
    Info("Now", writeScan),
    Action("Next one", goToNextScan)
        .about("Scan it with your phone, then come back here for the next one. The menu remembers where you are.")
        .needs(needs<Player::teleportNeeds>),
    Action("This one again", goToScan).needs(needs<Player::teleportNeeds>),
    Action("Previous one", goToPreviousScan).needs(needs<Player::teleportNeeds>),
    Action("Start again", startScansAgain),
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

const Feature teleportFeature = {.settings = settings, .frame = frame};

const Page teleportPage = {.title = "Teleport", .items = items};
