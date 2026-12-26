#include "teleport/teleport.hpp"

#include "common/common.hpp"
#include "teleport/aim.hpp"
#include "teleport/finds.hpp"
#include "teleport/place_list.hpp"
#include "teleport/scan_list.hpp"
#include "teleport/unlock.hpp"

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
    Thing,    /* the same, but small, so never from far away */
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
    {"Curiosities", Kind::Thing},
    {"Sculptures and Statues", Kind::Thing},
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

/* Whether a list of things to pick up has it too, such as a magazine among the curiosities. */
bool isPickedUp(const CatalogEntry &entry) {
    constexpr float close = 0.1F;
    const Vec3 spot = spotOf(entry);
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &other : group.entries) {
                const Vec3 place = spotOf(other);
                if (&other != &entry && __builtin_fabsf(place.x - spot.x) < close &&
                    __builtin_fabsf(place.y - spot.y) < close && kindOf(other) == Kind::Item) {
                    return true;
                }
            }
        }
    }
    return false;
}

Arrival arrivalFor(Kind kind, bool hasHeight) {
    const bool isSeen = kind == Kind::Scan || kind == Kind::Thing || kind == Kind::Wall;
    if (arrival == onTop || (!hasHeight && kind == Kind::High)) {
        return Arrival::Ground;
    }
    if (arrival == groundThere) {
        return kind == Kind::Thing ? Arrival::NearView : isSeen ? Arrival::View : Arrival::Beside;
    }
    if (hasHeight) {
        return isSeen ? Arrival::ViewOnFloor : Arrival::OnFloor;
    }
    return kind == Kind::Scan   ? Arrival::View
           : kind == Kind::Thing ? Arrival::NearView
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

/* --- What is done ------------------------------------------------------------------------------- */

constexpr int32_t mostPlaces = 10'240;
constexpr int32_t bitsEach = 32;
uint32_t doneBits[mostPlaces / bitsEach]; /* by the id of the entry */
bool skipsDone;

bool isDone(const CatalogEntry &entry) {
    return entry.id < mostPlaces && ((doneBits[entry.id / bitsEach] >> (entry.id % bitsEach)) & 1U) != 0;
}

void setDone(const CatalogEntry &entry, bool done) {
    if (entry.id < mostPlaces) {
        const uint32_t bit = 1U << (entry.id % bitsEach);
        uint32_t &bits = doneBits[entry.id / bitsEach];
        bits = done ? bits | bit : bits & ~bit;
    }
}

int32_t countDone(const CatalogGroup &group) {
    int32_t count = 0;
    for (const CatalogEntry &entry : group.entries) {
        count += isDone(entry) ? 1 : 0;
    }
    return count;
}

/* The game keeps what was found, so those places are done too. */
int32_t markFinds() {
    int32_t marked = 0;
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                if (!isDone(entry) && isFound(entry)) {
                    setDone(entry, true);
                    marked++;
                }
            }
        }
    }
    return marked;
}

void readFinds() {
    const FindCount count = countFinds();
    if (count.all == 0) {
        showHelp("The game has no list of finds now. Try again when your save is loaded.");
        return;
    }
    const int32_t marked = markFinds();
    static char text[96];
    showHelp(TextWriter(text).append("New check marks: ", marked, ". The game counts ", count.found, " of ", count.all, " finds.").text());
}

uint32_t doneIcon(const CatalogEntry &entry) {
    return isDone(entry) ? icons::check : 0;
}

/* The scans are in the lists of places too, with the same numbers. */
bool isSamePlace(const ScanTarget &target, const CatalogEntry &entry) {
    constexpr float close = 0.1F;
    const Vec3 spot = spotOf(entry);
    return __builtin_fabsf(spot.x - target.x) < close && __builtin_fabsf(spot.y - target.y) < close;
}

const CatalogEntry *entryOf(const ScanTarget &target) {
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                if (isSamePlace(target, entry)) {
                    return &entry;
                }
            }
        }
    }
    return nullptr;
}

/* What the phone can scan there, or nullptr. */
const ScanTarget *scanAt(const CatalogEntry &entry, bool &isLandmark) {
    isLandmark = true;
    for (const List<const ScanTarget> &list : scanLists) {
        for (const ScanTarget &target : list) {
            if (isSamePlace(target, entry)) {
                return &target;
            }
        }
        isLandmark = false; /* they are the first list */
    }
    return nullptr;
}

bool goToTarget(const ScanTarget &target, bool isLandmark) {
    if (target.view.x != 0.0F) {
        return goToView(target);
    }
    const Vec3 place = {.x = target.x, .y = target.y, .z = target.z + standing.z};
    return go(place, target.isInside ? Arrival::Inside : isLandmark ? Arrival::View : Arrival::NearView);
}

void goTo(const CatalogEntry &entry) {
    if (!Player::isTeleporting()) {
        rememberPlace(entry);
    }
    Kind kind = kindOf(entry);
    bool isLandmark = false;
    const ScanTarget *const target = arrival == exactPlace ? scanAt(entry, isLandmark) : nullptr;
    if (target != nullptr) {
        goToTarget(*target, isLandmark);
        return;
    }
    if (kind == Kind::Thing && isPickedUp(entry)) {
        kind = Kind::Item;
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
    markFinds();
    const int32_t size = group->entries.size();
    int32_t next = static_cast<int32_t>(tourNow[tourList[0] - 1]) + by;
    while (skipsDone && by != 0 && next >= 1 && next <= size && isDone(group->entries[next - 1])) {
        next += by;
    }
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

/* Also takes the mark away again. */
void markPlace() {
    const CatalogGroup *const group = tourGroup();
    const int32_t now = group != nullptr ? static_cast<int32_t>(tourNow[tourList[0] - 1]) - 1 : -1;
    if (group == nullptr || !group->entries.contains(now)) {
        showHelp("Go to a place first.");
        return;
    }
    const CatalogEntry &entry = group->entries[now];
    setDone(entry, !isDone(entry));
    showHelp(isDone(entry) ? "Marked as done." : "Not done any more.");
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

void leaveScanning(); /* below */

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
    leaveScanning();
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

constexpr int32_t scanKinds = 6;
constexpr const char *scanNames[] = {"Landmarks",       "Curiosities", "Sculptures",
                                     "No Flusher Tags", "Billboards",  "Street Art", nullptr};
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
    const bool goes = goToTarget(*target, scanKind == 0);
    if (goes) {
        hintAt = frameNumber() | 1U;
    }
}

void changeScan(int32_t by) {
    const int32_t size = scanLists[scanKind].size();
    int32_t next = static_cast<int32_t>(scanNow[scanKind]) + by;
    while (skipsDone && by != 0 && next >= 1 && next <= size) {
        const CatalogEntry *const entry = entryOf(scanLists[scanKind][next - 1]);
        if (entry == nullptr || !isDone(*entry)) {
            break;
        }
        next += by;
    }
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

/* --- Scanning a list with the player's phone ---------------------------------------------------- */

constexpr const char *waitNames[] = {"Wait for my R1", "Go on by itself", nullptr};
int32_t scanWait;

/* The game opens the app while this button is held. The menu learns which one it is from the player. */
constexpr const char *phoneNames[] = {"Learn it from me", "Up", "Right", "Down", "Left", "Touchpad", nullptr};
constexpr uint32_t phoneButtons[] = {0,
                                     buttons::padUp,
                                     buttons::padRight,
                                     buttons::padDown,
                                     buttons::padLeft,
                                     buttons::touchpad};
int32_t phoneButton;

enum class Scan : uint8_t { Off, Closing, Travel, Open, Wait, Turn, Hold, Done };
constexpr const char *scanStepNames[] = {"off", "closing", "travel", "open the phone", "wait", "turn", "hold R1", "done"};

struct Scanner {
    Scan step = Scan::Off;
    float seconds = 0.0F; /* in this step */
    uint64_t clock = 0;   /* of the last frame */
    const CatalogEntry *entry = nullptr;
    bool wasFound = false; /* before the menu came */
    bool isFound = false;
    bool triedAgain = false;
    bool opens = false;      /* the phone, or it is up already */
    uint32_t heldButton = 0; /* by the player */
    float heldFor = 0.0F;
    uint32_t lastLong = 0; /* the last one held for long */
} scanner;
Aim aim; /* keeps which way the sticks go */

/* In the third person the camera is some metres behind the player, and the phone's is where the player is. */
float cameraAway() {
    return (cameraPosition() - Player::current().position()).length();
}

bool isPhoneUp() {
    constexpr float near = 1.3F;
    return cameraAway() < near;
}

void setScan(Scan step) {
    char text[200];
    TextWriter(text)
        .append("scan: ", scanStepNames[static_cast<int32_t>(scanner.step)], " -> ", scanStepNames[static_cast<int32_t>(step)])
        .append(" after ", static_cast<int32_t>(scanner.seconds * 10.0F), " tenths, off by ", aim.degreesOff())
        .append(" degrees, camera away ", static_cast<int32_t>(cameraAway() * 10.0F), " tenths, found ", scanner.isFound ? 1 : 0);
    log(text);
    scanner.step = step;
    scanner.seconds = 0.0F;
}

void leaveScanning() {
    scanner = {};
}

void stopScanning(const char *why) {
    setScan(Scan::Off);
    showHelp(why);
}

void scanList() {
    if (scanner.step != Scan::Off) {
        stopScanning("Scanning stopped.");
        return;
    }
    if (collector.step != Step::Off) {
        stopCollecting("Stopped.");
    }
    scanner = {};
    setScan(Scan::Closing);
    showHelp("Close the menu to start.");
}

/* About the middle of the thing, but not so high that only the sky is seen. */
Vec3 lookAt(const ScanTarget &target) {
    constexpr float standingHeight = 1.0F; /* the middle of a person */
    constexpr float least = 1.2F;
    constexpr float steepest = 0.35F;
    constexpr float sky = 1000.0F;
    const Vec3 player = Player::current().position();
    const float ground = player.z - standingHeight;
    Vec3 place = {.x = target.x, .y = target.y};
    float top = ground;
    if (target.isInside || !surfaceBelow({.x = place.x, .y = place.y, .z = sky}, top)) {
        top = ground;
    }
    const float most = (place - player).horizontalLength() * steepest;
    const float middle = (top - ground) / 2.0F;
    place.z = ground + (middle > most ? most : middle);
    place.z = place.z < ground + least && top > ground - least ? ground + least : place.z;
    return place;
}

void askForScan(const ScanTarget &target) {
    char text[320];
    TextWriter out(text);
    out.append(target.name, phoneButtons[phoneButton] == 0 ? ": hold the phone button to open WAiNK, then press R1 once. "
                                                           : ": press R1 once when WAiNK is open. ");
    out.append("The menu aims and scans. ", target.hint);
    showHelp(text);
}

/* The one that was held for long before R1 is the one that opened the app. */
void learnPhoneButton(const Input &pad, float passed) {
    constexpr float isLong = 0.35F;
    uint32_t held = 0;
    for (const uint32_t button : phoneButtons) {
        held = held == 0 ? pad.held & button : held;
    }
    scanner.heldFor = held != 0 && held == scanner.heldButton ? scanner.heldFor + passed : 0.0F;
    scanner.heldButton = held;
    if (scanner.heldFor > isLong) {
        scanner.lastLong = held;
    }
    if (phoneButton != 0 || !pad.isPressed(buttons::r1) || scanner.lastLong == 0) {
        return;
    }
    for (int32_t i = 1; phoneNames[i] != nullptr; i++) {
        if (phoneButtons[i] == scanner.lastLong) {
            phoneButton = i;
            char text[96];
            TextWriter(text).append("scan: the phone button is ", phoneNames[i]);
            log(text);
        }
    }
}

void startAiming(const ScanTarget &target) {
    aim.start(lookAt(target));
    setScan(Scan::Turn);
}

void finishScan() {
    const bool isKnown = scanner.entry != nullptr && hasFind(*scanner.entry) && countFinds().all > 0;
    const bool isMissed = isKnown && !scanner.isFound;
    if (isMissed && !scanner.triedAgain && phoneButton != 0) { /* the app was closed, or we just closed it */
        scanner.triedAgain = true;
        setScan(Scan::Open);
        return;
    }
    if (isMissed && scanWait == 0) {
        showHelp("The game does not count it as scanned. Get it into the picture yourself, or press R1 to try again.");
        setScan(Scan::Wait);
        return;
    }
    if (scanner.entry != nullptr && !isMissed) {
        setDone(*scanner.entry, true);
    }
    showHelp(isMissed          ? "The game does not count it as scanned. Next one in 3 seconds. Open the menu to stay."
             : scanner.isFound ? "Scanned. Next one in 3 seconds. Open the menu to stay."
                               : "Next one in 3 seconds. Press R1 to try this one again, or open the menu to stay.");
    setScan(Scan::Done);
}

void scan() {
    constexpr float settling = 3.0F;
    constexpr float mostTurning = 5.0F;
    constexpr float holdingEach = 3.0F;
    constexpr float lettingGo = 0.3F; /* so that each try is a new press */
    constexpr float openingFor = 0.9F;
    constexpr float opened = 2.5F;
    constexpr float untouched = 5.0F;
    constexpr float longestFrame = 0.1F;
    constexpr float perSecond = 1'000'000.0F;
    constexpr float highers[] = {0.0F, 8.0F * degree, -6.0F * degree}; /* the height of a thing is not known */
    constexpr int32_t looks = sizeof highers / sizeof highers[0];
    if (scanner.step == Scan::Off) {
        return;
    }
    const uint64_t now = clockMicroseconds();
    const float sinceLast = static_cast<float>(now - scanner.clock) / perSecond;
    const float passed = sinceLast < longestFrame ? sinceLast : longestFrame;
    scanner.clock = now;
    const Input &pad = padInput();
    if (!Player::current().isAlive()) {
        stopScanning("Scanning stopped.");
        return;
    }
    if (isMenuOpen()) {
        if (scanner.step >= Scan::Open && scanner.step != Scan::Wait) {
            setScan(Scan::Wait);
        }
        scanner.seconds = 0.0F;
        return;
    }
    if (Player::isTeleporting()) {
        scanner.seconds = 0.0F;
        return;
    }
    scanner.seconds += passed;
    const ScanTarget *const target = scanTarget();
    if (scanner.step == Scan::Closing) {
        if (scanner.seconds > 1.0F && pad.held == 0) {
            changeScan(0);
            hintAt = 0;
            setScan(Scan::Travel);
        }
        return;
    }
    if (target == nullptr) {
        stopScanning("Scanning stopped.");
        return;
    }
    if (scanner.step == Scan::Travel && scanner.entry == nullptr) {
        scanner.entry = entryOf(*target);
        scanner.wasFound = scanner.entry != nullptr && isFound(*scanner.entry);
        scanner.isFound = false;
        scanner.triedAgain = false;
    }
    learnPhoneButton(pad, passed);
    if (scanner.step != Scan::Done && !scanner.isFound && !scanner.wasFound && scanner.entry != nullptr &&
        isFound(*scanner.entry)) { /* by the menu or by the player */
        scanner.isFound = true;
        finishScan();
        return;
    }
    const bool isDisturbed = (pad.pressed & ~buttons::r1) != 0;
    if (isDisturbed && (scanner.step == Scan::Open || scanner.step == Scan::Turn || scanner.step == Scan::Hold)) {
        showHelp(scanWait == 0 ? "Scanning waits. Press R1 to go on." : "Scanning goes on when you leave the buttons alone.");
        setScan(Scan::Wait);
        return;
    }
    switch (scanner.step) {
    case Scan::Travel: /* arrived; the first message says where the thing is */
        if (pad.isPressed(buttons::r1)) { /* no need to wait for the message */
            startAiming(*target);
        } else if (scanner.seconds > settling) {
            if (phoneButton != 0) {
                setScan(Scan::Open);
            } else {
                askForScan(*target); /* also when it goes on by itself: the button has to be learned once */
                setScan(Scan::Wait);
            }
        }
        break;
    case Scan::Open:
        if (scanner.seconds <= passed) {
            scanner.opens = !isPhoneUp();
        }
        if (scanner.opens && scanner.seconds < openingFor) {
            pretendButtons(phoneButtons[phoneButton]);
        } else if (scanner.seconds > opened) {
            if (scanWait == 0 && !scanner.triedAgain) {
                askForScan(*target);
                setScan(Scan::Wait);
            } else {
                startAiming(*target);
            }
        }
        break;
    case Scan::Wait:
        if (pad.held != 0 && !pad.isPressed(buttons::r1)) {
            scanner.seconds = 0.0F;
        }
        if (pad.isPressed(buttons::r1)) {
            startAiming(*target);
        } else if (scanWait != 0 && phoneButton != 0 && scanner.seconds > untouched) {
            setScan(Scan::Open);
        }
        break;
    case Scan::Turn:
        if (aim.update(0.0F) || scanner.seconds > mostTurning) {
            setScan(Scan::Hold);
        }
        break;
    case Scan::Hold: {
        const auto look = static_cast<int32_t>(scanner.seconds / holdingEach);
        if (look >= looks) {
            finishScan();
            break;
        }
        aim.update(highers[look]);
        if (scanner.seconds - (static_cast<float>(look) * holdingEach) > lettingGo) {
            pretendButtons(buttons::r1);
        }
        break;
    }
    case Scan::Done:
        if (pad.isPressed(buttons::r1)) {
            startAiming(*target);
        } else if (scanner.seconds > settling) {
            if (static_cast<int32_t>(scanNow[scanKind]) >= scanLists[scanKind].size()) {
                stopScanning("That was the last one in this list.");
                break;
            }
            changeScan(1);
            hintAt = 0;
            scanner.entry = nullptr;
            setScan(Scan::Travel);
        }
        break;
    case Scan::Off:
    case Scan::Closing:
        break;
    }
}

/* What to point the phone at, some seconds after the message about where it is. */
void frame() {
    constexpr uint32_t pause = 120;
    collect();
    scan();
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
            char text[320];
            TextWriter(text).append(target->name, ": scan ", target->what, ". ", target->hint);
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
    markFinds();
    int32_t sections = 0;
    int32_t lists = 0;
    for (const PlaceSection &section : placeSections) {
        if (sections == mostSections || lists + section.groups.size() > mostLists) {
            break;
        }
        catalogs[sections] = {.groups = section.groups, .choose = goTo, .needs = needs<Player::teleportNeeds>, .iconOf = doneIcon};
        const int32_t first = lists;
        for (const CatalogGroup &group : section.groups) {
            TextWriter label(listLabels[lists]);
            label.append(group.name, " (");
            if (const int32_t done = countDone(group); done > 0) {
                label.append(done).append(" of ");
            }
            label.append(group.entries.size()).append(")");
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

void init() {
    collector = {};
    scanner = {};
    aim = {};
}

constexpr Setting settings[] = {
    {"teleport_arrival", arrival, arrivalNames, 0},
    {"teleport_scan_kind", scanKind, scanNames, 0},
    {"teleport_scans", scanNow},
    {"teleport_scan_wait", scanWait, waitNames, 0},
    {"teleport_phone_button", phoneButton, phoneNames, 0},
    {"teleport_pick_up_button", pickUpButton, buttonNames, 0},
    {"teleport_collect_amount", amount, amountNames, 0},
    {"teleport_list", tourList},
    {"teleport_list_places", tourNow},
    {"teleport_done", doneBits},
    {"teleport_skips_done", skipsDone, true},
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
    Action("Mark this place as done, or not", markPlace).icon(icons::check).about("Done places have a check mark in the lists."),
    Action("Mark what I have found", readFinds)
        .about("Reads it from the game: landmarks, curiosities, sculptures, cards, relics and more.")
        .needs(needs<menu::addresses::discoverables>),
    Toggle("Skip what is done", skipsDone).about("For the tours. Scans with your phone are marked when the menu goes on."),
    Action("Start this list again", startListAgain),
    Section("Collect a list by itself"),
    Action("Start or stop collecting", collectList)
        .about("Goes on in the list above, picks up each thing with the button below, and goes to the next. The game counts them itself.")
        .needs(needs<Player::teleportNeeds>),
    Choice("Pick-up button", pickUpButton, buttonNames).about("The one the game shows when you stand at one."),
    Choice("How many", amount, amountNames).about("Try 3 first, and save your game before."),
    Section("Unlock"),
    Submenu("Unlock what can be found (test)", unlockPage).icon(icons::lock).about("The game marks them as found. You stay where you are."),
    Section("Scan them one by one"),
    Choice("List", scanKind, scanNames).withoutPosition(),
    Info("Now", writeScan),
    Action("Next one", goToNextScan)
        .about("Scan it with your phone, then come back here for the next one. The menu remembers where you are.")
        .needs(needs<Player::teleportNeeds>),
    Action("This one again", goToScan).needs(needs<Player::teleportNeeds>),
    Action("Previous one", goToPreviousScan).needs(needs<Player::teleportNeeds>),
    Action("Start again", startScansAgain),
    Action("Scan with my phone", scanList)
        .about("At the first one, hold the phone button to open WAiNK, then press R1 once. The menu learns the button, aims, and holds R1.")
        .needs(needs<Player::teleportNeeds, Aim::needs>),
    Choice("After each one", scanWait, waitNames)
        .about("Go on by itself also opens the app and does not wait for R1. It goes on when you leave the buttons alone."),
    Choice("Phone button", phoneButton, phoneNames).about("The one that opens WAiNK while you hold it."),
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

const Feature teleportFeature = {.settings = settings, .init = init, .frame = frame};

const Page teleportPage = {.title = "Teleport", .items = items};
