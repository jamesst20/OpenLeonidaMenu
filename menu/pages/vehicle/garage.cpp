#include "vehicle/garage.hpp"

#include "common/bring_vehicle.hpp"
#include "common/game_marks.hpp"
#include "common/slot_names.hpp"
#include "vehicle/saved_car.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

constexpr IntRange banks = {.min = 1, .max = 10, .step = 1, .initial = 1};
constexpr IntRange slots = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t bank;
int32_t slot;
SavedCar cars[banks.max * slots.max];
SlotName names[count(cars)];

constexpr IntRange mainRange = {.min = 0, .max = count(cars), .step = 1, .initial = 0};
int32_t mainNumber; /* the place of the main one from 1, or 0 */
SavedCar old;       /* the one personal vehicle of earlier versions, which becomes the main one */

/* --- The vehicles themselves ------------------------------------------------------------------- */

/*
 * A place in the list stands for a vehicle in the world too: the one that was kept there, or the last one that the
 * player got from it. The menu keeps it, brings it instead of making another one, and the next vehicle does not remove
 * it. So what the player left in it is still there. The settings have its handle, for a menu that starts again in the
 * same game. The game is asked for a mark on the map, which it does not always give.
 */
constexpr int32_t handleNumbers = 4;
constexpr int32_t mostOut = 5; /* each one stays loaded */
constexpr auto markNeeds = listOf<menu::natives::markAddFor, menu::natives::markName, menu::natives::markRemove>;

uint32_t out[count(cars)][handleNumbers];
int32_t marks[count(cars)]; /* on the map, or 0 */
bool isAsked[count(cars)];  /* for a mark, once for each vehicle */
int32_t awaited = -1;       /* the place whose vehicle is on its way */
Vehicle before;             /* the one that the player got last, when it was asked for */
uint32_t askedAt;

Vehicle vehicleOf(int32_t place) {
    const uint32_t *const numbers = out[place];
    if ((numbers[0] | numbers[1] | numbers[2] | numbers[3]) == 0 || cars[place].isEmpty()) {
        return {};
    }
    const Vehicle vehicle(
        Handle{.lo = (uint64_t{numbers[1]} << 32U) | numbers[0], .hi = (uint64_t{numbers[3]} << 32U) | numbers[2]});
    /* A handle from an earlier game may stand for something else by now. */
    return vehicle && static_cast<VehicleModel>(vehicle.model()) == cars[place].model() ? vehicle : Vehicle();
}

int32_t placeOf(const Vehicle &vehicle) {
    for (int32_t i = 0; vehicle && i < count(cars); i++) {
        if (vehicleOf(i) == vehicle) {
            return i;
        }
    }
    return -1;
}

void removeMark(int32_t place) {
    if (marks[place] != 0 && areKnown(needs<markNeeds>)) {
        menu::natives::markRemove.call(&marks[place]);
    }
    marks[place] = 0;
}

void addMark(int32_t place, const Vehicle &vehicle) {
    constexpr uint32_t style = markStyles::personalVehicle;
    isAsked[place] = true;
    if (!areKnown(needs<markNeeds>)) {
        return;
    }
    removeMark(place);
    marks[place] = menu::natives::markAddFor.call<int32_t>(style, vehicle, style, 0, Handle{}, 0);
    if (marks[place] != 0) {
        menu::natives::markName.call(marks[place], style);
    }
}

void untie(int32_t place) {
    removeMark(place);
    isAsked[place] = false;
    for (uint32_t &number : out[place]) {
        number = 0;
    }
}

int32_t outCount() {
    int32_t found = 0;
    for (int32_t i = 0; i < count(cars); i++) {
        found += vehicleOf(i) ? 1 : 0;
    }
    return found;
}

/* A script of the game that has it may need it, and keeps it as well. */
void keep(const Vehicle &vehicle) {
    if (areKnown(needs<natives::entityKeep>) && !vehicle.isFromMission()) {
        vehicle.keep();
    }
}

/* Returns false when too many are out there already. */
bool tie(int32_t place, const Vehicle &vehicle) {
    if (const int32_t other = placeOf(vehicle); other >= 0) {
        untie(other); /* it stands for one place */
    }
    untie(place);
    if (outCount() >= mostOut) {
        return false;
    }
    const Handle handle = vehicle.handle();
    out[place][0] = static_cast<uint32_t>(handle.lo);
    out[place][1] = static_cast<uint32_t>(handle.lo >> 32U);
    out[place][2] = static_cast<uint32_t>(handle.hi);
    out[place][3] = static_cast<uint32_t>(handle.hi >> 32U);
    keep(vehicle);
    addMark(place, vehicle);
    return true;
}

void tellWhenNotTied(bool isTied) {
    if (!isTied) {
        showProblem("Five of your vehicles are out there already, so the menu does not look after this one.");
    }
}

/* A new one like it, which stands for this place once it is there. */
void make(int32_t place) {
    static VehiclePart room[mostWornParts];
    untie(place);
    awaited = place;
    before = lastSpawnedVehicle();
    askedAt = frameNumber();
    getVehicle(cars[place].model(), {}, cars[place].parts(room), cars[place].plateText());
}

void frame() {
    constexpr uint32_t second = 30;    /* frames */
    constexpr uint32_t patience = 600; /* for a vehicle to load */
    if (awaited >= 0) {
        if (const Vehicle now = lastSpawnedVehicle(); now && now != before) {
            tellWhenNotTied(tie(awaited, now));
            awaited = -1;
        } else if (frameNumber() - askedAt > patience) {
            awaited = -1;
        }
    }
    if (pacedFrames() % second != 0) {
        return;
    }
    for (int32_t i = 0; i < count(cars); i++) {
        if ((out[i][0] | out[i][1] | out[i][2] | out[i][3]) == 0) {
            continue;
        }
        if (const Vehicle vehicle = vehicleOf(i)) {
            keep(vehicle); /* a script may have let go of it */
            if (!isAsked[i]) {
                addMark(i, vehicle); /* a menu that started again */
            }
        } else {
            untie(i); /* it is gone */
        }
    }
}

/* It may have other parts since. */
void left(const Vehicle &last) {
    if (const int32_t place = placeOf(last); place >= 0 && areKnown(needs<Vehicle::partNeeds>)) {
        cars[place].save(last);
    }
}

constexpr Events events = {.vehicleLeft = left};

/* The marks are of this menu, and the next one asks for its own. */
bool stop() {
    for (int32_t i = 0; i < count(cars); i++) {
        removeMark(i);
    }
    return true;
}

/* --- The list ---------------------------------------------------------------------------------- */

char labels[count(cars)][sizeof(SlotName)];
int32_t at;  /* the place of the vehicle whose page is open */
bool isMain; /* whether that one is the main one */

void writeLabels();

/* Behind the others, so that the newest is the last one. Without room there, the first one that is empty, or the
 * number of places when none is. */
int32_t freePlace() {
    int32_t behind = count(cars);
    while (behind > 0 && cars[behind - 1].isEmpty()) {
        behind--;
    }
    if (behind < count(cars)) {
        return behind;
    }
    int32_t place = 0;
    while (place < count(cars) && !cars[place].isEmpty()) {
        place++;
    }
    return place;
}

void writeName(TextWriter &out, int32_t place) {
    if (cars[place].isEmpty()) {
        out.write("Empty");
    } else if (names[place][0] != '\0') {
        out.append(Name{names[place]});
    } else {
        const VehicleInfo *const info = infoOf(cars[place].model());
        out.append(info ? RowText(Name{nameOf(*info)}) : "A vehicle");
    }
}

int32_t placeOf(const Item &row) {
    return static_cast<int32_t>(&row.context<SavedCar>() - cars);
}

VehicleCard cardAt(int32_t place) {
    const Vehicle vehicle = vehicleOf(place);
    return vehicle ? VehicleCard::of(vehicle) : VehicleCard{.model = cars[place].model()};
}

/* Beside its name: how far away it is, or that it is not out there. */
void writeState(TextWriter &out, const Item &row) {
    const Vehicle vehicle = vehicleOf(placeOf(row));
    if (!vehicle) {
        out.write("Not out");
    } else if (areKnown(needs<natives::entityPosition>)) {
        out.append(static_cast<int32_t>(Player::current().position().distance(vehicle.position())), " m");
    } else {
        out.write("Out there");
    }
}

bool hasVehicle() {
    if (!Player::current().lastVehicle()) {
        showProblem("Get in a vehicle first.");
        return false;
    }
    return true;
}

void keepNow() {
    if (!hasVehicle()) {
        return;
    }
    const Vehicle vehicle = Player::current().lastVehicle();
    if (const int32_t place = placeOf(vehicle); place >= 0) {
        cars[place].save(vehicle);
        showHelp("The menu keeps it already. Its parts and paint are saved anew.");
        return;
    }
    const int32_t place = freePlace();
    if (place == count(cars)) {
        showProblem("There is no room for more. Delete one from the list first.");
        return;
    }
    cars[place].save(vehicle);
    if (cars[place].isEmpty()) {
        showProblem("This vehicle cannot be kept.");
        return;
    }
    names[place][0] = '\0';
    const bool isTied = tie(place, vehicle);
    if (mainNumber == 0) {
        mainNumber = place + 1; /* the first one */
    }
    writeLabels();
    if (isTied) {
        showHelp({"Saved: {1}", Name{labels[place]}});
    }
    tellWhenNotTied(isTied);
}

void bringMain() {
    const int32_t place = mainNumber - 1;
    if (place < 0 || cars[place].isEmpty()) {
        showProblem("Choose your main vehicle first, on its page.");
    } else if (const Vehicle vehicle = vehicleOf(place); vehicle && areKnown(needs<bringVehicleNeeds>)) {
        bringVehicle(vehicle);
    } else {
        make(place);
        showHelp("Your main vehicle was gone. This is a new one like it, without what was in the old one.");
    }
}

/* --- The page of one of them ------------------------------------------------------------------- */

/* Why a row is of no use now, or nullptr. All rows stay where they are, so that the player finds them. */
const char *whyNotOut() {
    return vehicleOf(at) ? nullptr : "It is not out there";
}

const char *whyOut() {
    return vehicleOf(at) ? "It is out there already" : nullptr;
}

/* A row that is on quick access may be used for a place that is empty since. */
bool isThere() {
    if (cars[at].isEmpty()) {
        showProblem("This slot is empty.");
        return false;
    }
    return true;
}

void bringIt() {
    const Vehicle vehicle = vehicleOf(at);
    if (!isThere()) {
        return;
    }
    if (!vehicle) {
        showProblem("It is not out there. Get a new one like it.");
    } else if (Player::current().vehicle() == vehicle) {
        showProblem("You sit in it.");
    } else {
        bringVehicle(vehicle); /* the same one, with what is in it */
    }
}

void goToIt() {
    constexpr Vec3 beside = {.x = 3.0F};
    const Vehicle vehicle = vehicleOf(at);
    if (!isThere()) {
        return;
    }
    if (!vehicle) {
        showProblem("It is not out there. Get a new one like it.");
    } else if (Player::current().vehicle() == vehicle) {
        showProblem("You sit in it.");
    } else if (!Player::teleport(vehicle.position() + beside, Arrival::Nearby)) {
        showProblem("You cannot go there now.");
    }
}

void markIt() {
    const Vehicle vehicle = vehicleOf(at);
    if (!isThere()) {
        return;
    }
    if (!vehicle) {
        showProblem("It is not out there. Get a new one like it.");
        return;
    }
    const Vec3 position = vehicle.position();
    menu::natives::setWaypoint.call(position.x, position.y, position.z, 0);
    showHelp("The waypoint is on it.");
}

void makeIt() {
    if (!isThere()) {
        return;
    }
    if (vehicleOf(at)) {
        showProblem("It is out there already.");
    } else {
        make(at);
    }
}

void setMain() {
    mainNumber = isMain ? at + 1 : 0;
}

void askToReplace() {
    if (!isThere() || !hasVehicle()) {
        return;
    }
    ask("Replace what is saved here?", {"{1} is gone for good. What you have now takes its place.", Name{labels[at]}},
        [place = at] {
            if (const Vehicle vehicle = Player::current().lastVehicle()) {
                cars[place].save(vehicle);
                const bool isTied = tie(place, vehicle);
                writeLabels();
                showHelp("It is replaced.");
                tellWhenNotTied(isTied);
            }
        });
}

void rename() {
    if (isThere() && !typeSlotName(names[at], writeLabels)) {
        showProblem("The keyboard cannot open now.");
    }
}

void stopKeeping() {
    if (isThere()) {
        untie(at);
        showHelp("The menu does not look after it any more. It stays in the list.");
    }
}

const Page &pageOf(int32_t place);

void askToDelete() {
    if (!isThere()) {
        return;
    }
    ask("Clear what is saved here?", {"{1} is gone for good.", Name{labels[at]}}, [place = at] {
        cars[place].clear();
        names[place][0] = '\0';
        untie(place);
        if (mainNumber == place + 1) {
            mainNumber = 0;
        }
        showHelp("It is cleared.");
        if (isPageOpen(pageOf(place))) {
            closePage();
        }
    });
}

constexpr Item vehicleItems[] = {
    Action("Bring it here", bringIt)
        .disabledFor(whyNotOut)
        .needs(needs<bringVehicleNeeds>)
        .about("The same vehicle, with what is in it"),
    Action("Go to it", goToIt)
        .disabledFor(whyNotOut)
        .needs(needs<Player::teleportNeeds, natives::entityPosition>)
        .about("Takes you beside it, with the vehicle you are in"),
    Action("Put a waypoint on it", markIt)
        .disabledFor(whyNotOut)
        .needs(needs<menu::natives::setWaypoint, natives::entityPosition>)
        .about("The map then leads you to where it is now"),
    Action("Get a new one like it", makeIt)
        .disabledFor(whyOut)
        .needs(needs<vehicleNeeds, Vehicle::partNeeds>)
        .about("With its parts and paint, but with nothing in it"),
    Toggle("My main vehicle", isMain).onChange(setMain).about("The one that Bring my main vehicle brings"),
    Action("Replace it with the one I have", askToReplace)
        .needs(needs<Vehicle::partNeeds>)
        .about("This place in the list then stands for the vehicle you have now"),
    Action("Rename", rename).about("A name of your own for it in the list"),
    Action("Stop keeping it", stopKeeping)
        .disabledFor(whyNotOut)
        .about("The menu no longer looks after the one out there; it stays in the list"),
    Action("Delete it from the list", askToDelete).about("The vehicle out there stays where it is"),
};

void openVehicle(const Page &page);

constexpr SlotKeys<count(cars)> rowIds("slot_", 1);

/* A row and a page for each place. They are the same ones each time, so that the player can add them to something. */
struct Kept {
    Page pages[count(cars)];
    Item rows[count(cars)];

    constexpr Kept() {
        for (int32_t i = 0; i < count(cars); i++) {
            pages[i] = {
                .title = "My vehicle",
                .items = vehicleItems,
                .opened = openVehicle,
                .picture = [](const Item & /*row*/) { return cardAt(at).picture(); },
                .facts = [](PictureFacts &facts, const Item & /*row*/) { cardAt(at).write(facts); },
                .hasFixedRows = true,
                .writeTitle = [](TextWriter &title) { writeName(title, at); },
            };
            rows[i] = Submenu(Name{labels[i]}, pages[i])
                          .with(&cars[i])
                          .thereWhile([](const Item &row) { return !cars[placeOf(row)].isEmpty(); })
                          .shows(writeState)
                          .id(rowIds.text[i])
                          .about("Cross opens what you can do with it: bring it, go to it, and more");
        }
    }
};

constinit Kept kept;

const Page &pageOf(int32_t place) {
    return kept.pages[place];
}

void openVehicle(const Page &page) {
    at = static_cast<int32_t>(&page - kept.pages);
    isMain = mainNumber == at + 1;
}

void writeLabels() {
    for (int32_t i = 0; i < count(cars); i++) {
        char label[sizeof labels[i]];
        TextWriter text(label);
        writeName(text, i);
        setSlotLabel(labels[i], label);
    }
}

constexpr VehicleCardSource mainCard = {[] { return mainNumber > 0 ? cardAt(mainNumber - 1) : VehicleCard{}; }};

constexpr Item keepItems[] = {
    Action("Keep the vehicle I have now", keepNow)
        .with(&lastVehicleCard)
        .foundBy("save car personal")
        .needs(needs<Vehicle::partNeeds>)
        .about("The one you sit in or used last: the menu looks after it and what is in it"),
    Action("Bring my main vehicle", bringMain)
        .with(&mainCard)
        .foundBy("personal car")
        .needs(needs<vehicleNeeds, Vehicle::partNeeds>)
        .about("The one you chose as main on its page; a new one like it when it is gone"),
};

void writeChosen(TextWriter &text) {
    writeName(text, ((bank - 1) * slots.max) + slot - 1);
}

/* --- Settings -------------------------------------------------------------------------------- */

constexpr SlotKeys<count(cars)> keys("garage");
constexpr SlotKeys<count(cars)> nameKeys("garage_name");
constexpr SlotKeys<count(cars)> plateKeys("garage_plate");
constexpr SlotKeys<count(cars)> outKeys("garage_out");

template <typename T, T... i> struct Settings {
    // NOLINTNEXTLINE(readability-identifier-naming): a constant, which the linter does not see in a template
    static constexpr Setting table[] = {
        {"garage_bank", bank, banks},
        {"garage_slot", slot, slots},
        {"garage_main", mainNumber, mainRange},
        {"personal_vehicle", old.numbers()},
        {"personal_vehicle_plate", old.plateText().letters},
        {keys.text[i], cars[i].numbers()}...,
        {nameKeys.text[i], names[i]}...,
        {plateKeys.text[i], cars[i].plateText().letters}...,
        {outKeys.text[i], out[i]}...,
    };
};

using AllSettings = __make_integer_seq<Settings, int32_t, count(cars)>;

constexpr Item bankItems[] = {
    Number("Bank", bank, banks).about("The guards use one bank: 10 of your vehicles, in the order you saved them"),
    Number("Slot", slot, slots).about("The vehicle of the bank that comes first"),
    Info("In this slot", writeChosen).about("The first vehicle that your guards take"),
};

void init() {
    awaited = -1;
    for (int32_t i = 0; i < count(cars); i++) {
        marks[i] = 0;
        isAsked[i] = false;
    }
    if (const int32_t place = freePlace(); !old.isEmpty() && place < count(cars)) {
        cars[place] = old;
        names[place][0] = '\0';
        mainNumber = place + 1;
    }
    old.clear();
    writeLabels();
}

} // namespace

const Feature garageFeature = {
    .settings = AllSettings::table,
    .init = init,
    .frame = frame,
    .events = &events,
    .stop = stop,
};

const Rows keptVehicleRows = kept.rows;
const Rows keepVehicleRows = keepItems;

const Page garagePage = {.title = "Which saved vehicles", .items = bankItems};

void openMyVehicles(const Page & /*page*/) {
    writeLabels();
}

VehicleCard myVehicleCard(const Item &row) {
    if (row.kind() == ItemKind::Submenu) {
        return row.hasContext() ? cardAt(placeOf(row)) : VehicleCard{};
    }
    return VehicleCardSource::cardOf(row);
}

bool isSavedVehicle(const Vehicle &vehicle) {
    return placeOf(vehicle) >= 0;
}

void keepVehicleNow() {
    keepNow();
}

int32_t keptVehiclesOut(List<Vehicle> room) {
    int32_t found = 0;
    for (int32_t i = 0; i < count(cars) && found < room.size(); i++) {
        if (const Vehicle vehicle = vehicleOf(i)) {
            room[found++] = vehicle;
        }
    }
    return found;
}

GarageVehicle garageVehicle(int32_t turn) {
    static VehiclePart room[mostWornParts];
    const SavedCar *filled[slots.max] = {};
    int32_t filledCount = 0;
    for (int32_t i = 0; i < slots.max; i++) {
        const int32_t place = (slot - 1 + i) % slots.max;
        const SavedCar &car = cars[((bank - 1) * slots.max) + place];
        if (!car.isEmpty()) {
            filled[filledCount++] = &car;
        }
    }
    if (filledCount == 0) {
        return {};
    }
    const SavedCar &car = *filled[turn % filledCount];
    return {.model = car.model(), .parts = car.parts(room), .plateText = car.plateText()};
}

void writeGarageSlot(TextWriter &out) {
    writeChosen(out);
}
