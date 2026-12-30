#include "vehicle/keep_vehicle.hpp"

using namespace ol;

namespace {

/* --- The script that knows the garages ------------------------------------------------------- */

constexpr uint32_t garageName = 0x472d68eb;
constexpr ScriptObject::Kind garageKind = {.id = 0x2c8cd7bd1508eaf5, .methods = 0xb9};

constexpr ScriptObject::Method countPlaces = {
    .slot = 0x33,
    .code = menu::values::garagePlaces,
    .starts = 0xd93cfb087afaab37,
};
constexpr ScriptObject::Method countUsed = {
    .slot = 0x34,
    .code = menu::values::garageUsed,
    .starts = 0x0bddb6a7fee096d6,
};
constexpr ScriptObject::Method removeVehicle = {
    .slot = 0x8e,
    .code = menu::values::garageRemove,
    .starts = 0x8cb7b6a7bfaa96d6,
};
constexpr ScriptObject::Method addVehicle = {
    .slot = 0x9b,
    .code = menu::values::garageAdd,
    .starts = 0x21e8b6a77a0396d6,
};

/* What the shops ask before they sell a stolen vehicle back to the player. Another service keeps it. */
constexpr uint32_t rulesOwnerName = 0x0eb4a306;
constexpr ScriptObject::Kind rulesOwnerKind = {.id = 0x86b3cc08ce435ca6, .methods = 7};
constexpr uint32_t rulesPlace = 0x18;
constexpr ScriptObject::Kind rulesKind = {.id = 0xca4027c183251116, .methods = 9};
constexpr ScriptObject::Method checkVehicle = {
    .slot = 8,
    .code = menu::values::garageCheck,
    .starts = 0x5d3eb6a7137c96d6,
};

/* What it answers. The others are for special vehicles too. */
enum Answer : uint32_t { Allowed = 0, Broken = 1, OwnedAlready = 2, HasTracker = 5, HasOtherTracker = 6 };

struct Garage {
    ScriptObject itself;
    ScriptObject rules;

    static Garage find() {
        const ScriptObject owner = ScriptObject::service(rulesOwnerName, rulesOwnerKind);
        return {.itself = ScriptObject::service(garageName, garageKind), .rules = owner.member(rulesPlace, rulesKind)};
    }

    [[nodiscard]] bool isAsExpected() const {
        return itself.has(countPlaces) && itself.has(countUsed) && itself.has(removeVehicle) &&
               itself.has(addVehicle) && rules.has(checkVehicle) && canReadOwnedVehicles();
    }

    [[nodiscard]] bool isReady() const { return itself.isReady() && rules.isReady(); }
};

/* --- What was added -------------------------------------------------------------------------- */

/* The game gives every vehicle an id of its own, in every save. */
struct KeptVehicle {
    uint32_t id;
    uint32_t nameKey;
};

constexpr int32_t mostKept = 16;
constexpr int32_t numbersOfOne = sizeof(KeptVehicle) / sizeof(uint32_t);
uint32_t keptNumbers[mostKept * numbersOfOne]; /* the newest first */

void remember(const KeptVehicle &vehicle) {
    for (int32_t i = count(keptNumbers) - 1; i >= numbersOfOne; i--) {
        keptNumbers[i] = keptNumbers[i - numbersOfOne];
    }
    keptNumbers[0] = vehicle.id;
    keptNumbers[1] = vehicle.nameKey;
}

/* --- What is going on ------------------------------------------------------------------------ */

enum class Work : uint8_t { None, Add, Remove };
enum class Step : uint8_t { Start, Wait };

constexpr uint32_t framesToStart = 60; /* paced frames */
constexpr uint32_t framesToWait = 300;
constexpr int32_t placesToLeave = 2;

Work work;
Step step;
uint32_t stepAt;    /* a paced frame */
uint32_t lastFrame; /* that the player was in control */
Vehicle added;
OwnedVehicle chosen;                                /* to remove, or what the new one will be like */
FixedList<OwnedVehicle, OwnedVehicle::most> before; /* what the player owned */

const VehicleInfo *infoOf(const Vehicle &vehicle) {
    return ol::infoOf(static_cast<VehicleModel>(vehicle.model()));
}

void begin(Work which) {
    work = which;
    step = Step::Start;
    stepAt = pacedFrames();
    lastFrame = frameNumber();
}

bool isBusy() {
    if (work == Work::None) {
        return false;
    }
    showProblem("Wait until the last vehicle is done.");
    return true;
}

void endWith(const char *problem) {
    work = Work::None;
    showProblem(problem);
}

void endWell(const char *name, const char *rest) {
    work = Work::None;
    char text[128];
    TextWriter(text).append("The ", name, rest);
    showHelp(text);
}

bool canBeKept(VehicleKind kind) {
    switch (kind) {
    case VehicleKind::Bicycle:
    case VehicleKind::Boat:
    case VehicleKind::Helicopter:
    case VehicleKind::Plane:
    case VehicleKind::Train:
    case VehicleKind::Trailer:
        return false;
    default:
        return true;
    }
}

/* Why nothing can be changed now, or nullptr. */
const char *reasonToWait() {
    if (Player::current().wantedLevel() > 0) {
        return "Lose the police first.";
    }
    if (isAnyMissionRunning()) {
        return "Finish the current mission first.";
    }
    return nullptr;
}

const char *reasonAgainst(const Vehicle &vehicle) {
    if (!vehicle) {
        return "Get in the vehicle first.";
    }
    const VehicleInfo *const info = infoOf(vehicle);
    if (!info || info->textKey == 0 || !canBeKept(info->kind)) {
        return "The game has no place for this kind of vehicle.";
    }
    return reasonToWait();
}

const char *reasonFrom(uint64_t answer) {
    switch (answer) {
    case Allowed:
        return nullptr;
    case Broken:
        return "It is too broken. Repair it first.";
    case OwnedAlready:
        return "This vehicle is already yours.";
    case HasTracker:
    case HasOtherTracker:
        return "It has a tracker. Take it off first, under Protection.";
    default:
        return "The game does not let you own this vehicle.";
    }
}

/* --- Adding ---------------------------------------------------------------------------------- */

void logAnswers(uint32_t answer, int32_t places, int32_t used) {
    char text[96];
    TextWriter(text).append("garage: the game answers ", static_cast<int32_t>(answer), ", ", used, " of ", places,
                            " places taken");
    log(text);
}

/* Only asks the game. Returns nullptr when it may be added. */
const char *askGame(const Garage &garage, const Vehicle &vehicle) {
    constexpr uint64_t rulesOfShops = 0x2a9;
    constexpr const char *unexpected = "The garage is not as expected. Nothing was changed.";
    const Handle handle = vehicle.handle();
    const uint64_t question[] = {handle.lo, handle.hi, rulesOfShops, 0};
    uint64_t answer = 0;
    uint64_t places = 0;
    uint64_t used = 0;
    if (!garage.rules.call(checkVehicle, question, &answer) || !garage.itself.call(countPlaces, {}, &places) ||
        !garage.itself.call(countUsed, {}, &used)) {
        return unexpected;
    }
    const auto all = static_cast<int32_t>(places);
    const auto taken = static_cast<int32_t>(used);
    logAnswers(static_cast<uint32_t>(answer), all, taken);
    if (const char *const reason = reasonFrom(static_cast<uint32_t>(answer))) {
        return reason;
    }
    if (all < 1 || all > OwnedVehicle::most || taken < 0 || taken > ownedVehicles().size()) {
        return unexpected;
    }
    if (all - taken < placesToLeave) {
        /* For the last place, the game would hand one of the others to somebody else. */
        return "Your garage is full. It needs two free places.";
    }
    const auto item = menu::natives::vehicleItem.call<uint32_t>(vehicle);
    if (item == 0 || menu::natives::itemVariant.call<uint32_t>(item) == 0) {
        return "The game cannot save the look of this vehicle.";
    }
    return nullptr;
}

/* The same as when a shop makes one the player's own. */
void add(const Garage &garage, const Vehicle &vehicle) {
    constexpr uint32_t reason = 0x59f0b5b9;
    const Handle handle = vehicle.handle();
    const uint64_t arguments[] = {
        handle.lo, handle.hi, 0,      0,    /* which garage and place: the game chooses */
        0,         1,         0,      1, 1, /* tells the player */
        1,                                  /* keeps the plate */
        0,         0,         reason,
    };
    garage.itself.call(addVehicle, arguments); /* the result shows in the list */
}

void startAdding(const Garage &garage) {
    const Vehicle vehicle = Player::current().vehicle();
    if (vehicle != added) {
        endWith("Stay in the vehicle until it is yours.");
        return;
    }
    const char *reason = reasonAgainst(vehicle);
    if (!reason) {
        reason = askGame(garage, vehicle);
    }
    if (reason) {
        endWith(reason);
        return;
    }
    before = ownedVehicles();
    if (before.isFull()) {
        endWith("Your garage is full.");
        return;
    }
    chosen = {.nameKey = infoOf(vehicle)->textKey};
    add(garage, vehicle);
}

bool has(const FixedList<OwnedVehicle, OwnedVehicle::most> &vehicles, uint32_t id) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const OwnedVehicle &vehicle : vehicles) {
        if (vehicle.id == id) {
            return true;
        }
    }
    return false;
}

/* It counts only when it is the one thing that changed, so that a vehicle of the game is never taken for one of the
 * menu. */
void lookForNewOne() {
    const auto now = ownedVehicles();
    for (const OwnedVehicle &old : before) {
        if (!has(now, old.id)) {
            return;
        }
    }
    for (const OwnedVehicle &vehicle : now) {
        if (now.size() == before.size() + 1 && vehicle.nameKey == chosen.nameKey && !has(before, vehicle.id)) {
            remember({.id = vehicle.id, .nameKey = vehicle.nameKey});
            endWell(nameOf(vehicle), " is yours now.");
            return;
        }
    }
}

void askToKeep() {
    if (isBusy()) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (const char *const reason = reasonAgainst(vehicle)) {
        showProblem(reason);
        return;
    }
    char text[128];
    TextWriter(text).append("The ", nameOf(*infoOf(vehicle)), " becomes yours. This is saved with your game.");
    ask("Add it to your garage?", text, [vehicle] {
        if (!isBusy()) {
            added = vehicle;
            begin(Work::Add);
        }
    });
}

/* --- Taking one away ------------------------------------------------------------------------- */

bool isStillOwned(const OwnedVehicle &wanted) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const OwnedVehicle &vehicle : ownedVehicles()) {
        if (vehicle.id == wanted.id && vehicle.nameKey == wanted.nameKey) {
            return true;
        }
    }
    return false;
}

const char *reasonAgainstRemoving() {
    if (Player::current().vehicle()) {
        return "Get out of your vehicle first.";
    }
    return reasonToWait();
}

void startRemoving(const Garage &garage) {
    constexpr uint64_t byPlayer = 2;
    const char *reason = reasonAgainstRemoving();
    if (!reason && (!isStillOwned(chosen) || !isKeptByMenu(chosen))) {
        reason = "It is not in your garage any more.";
    }
    if (reason) {
        endWith(reason);
        return;
    }
    const uint64_t arguments[] = {chosen.id, byPlayer};
    uint64_t isGone = 0;
    garage.itself.call(removeVehicle, arguments, &isGone); /* the result shows in the list */
}

/* --- In every frame -------------------------------------------------------------------------- */

void start() {
    const Garage garage = Garage::find();
    if (!garage.isAsExpected()) {
        endWith("The garage is not as expected. Nothing was changed.");
        return;
    }
    if (!garage.isReady()) {
        if (pacedFrames() - stepAt > framesToStart) {
            endWith("The game is busy. Try again in a moment.");
        }
        return;
    }
    step = Step::Wait;
    stepAt = pacedFrames();
    if (work == Work::Add) {
        startAdding(garage);
    } else {
        startRemoving(garage);
    }
}

void wait() {
    if (work == Work::Add) {
        lookForNewOne();
    } else if (!isStillOwned(chosen)) {
        endWell(nameOf(chosen), " is no longer yours.");
    }
    if (work != Work::None && pacedFrames() - stepAt > framesToWait) {
        endWith(work == Work::Add ? "The game did not add it." : "The game did not remove it.");
    }
}

void frame() {
    if (work == Work::None) {
        return;
    }
    if (frameNumber() - lastFrame > 1) {
        endWith("Something came between. Look in your garage."); /* another save may be loaded */
        return;
    }
    lastFrame = frameNumber();
    showWorking();
    if (step == Step::Start) {
        start();
    } else {
        wait();
    }
}

const Setting settings[] = {
    {"garage_added_vehicles", keptNumbers},
};

} // namespace

bool isKeptByMenu(const OwnedVehicle &vehicle) {
    for (int32_t i = 0; i < count(keptNumbers); i += numbersOfOne) {
        if (vehicle.id != 0 && keptNumbers[i] == vehicle.id && keptNumbers[i + 1] == vehicle.nameKey) {
            return true;
        }
    }
    return false;
}

void giveUpVehicle(const Item &row) {
    const OwnedVehicle vehicle = row.context<OwnedVehicle>();
    if (isBusy()) {
        return;
    }
    if (const char *const reason = reasonAgainstRemoving()) {
        showProblem(reason);
        return;
    }
    char text[128];
    TextWriter(text).append("The ", nameOf(vehicle), " is no longer yours then. This is saved with your game.");
    ask("Remove it from your garage?", text, [vehicle] {
        if (!isBusy()) {
            chosen = vehicle;
            begin(Work::Remove);
        }
    });
}

const Item keepVehicleRow = Action("Add this vehicle to my garage", askToKeep)
                                .foundBy("own buy keep car")
                                .needs(needs<keepVehicleNeeds>)
                                .about("The one you sit in, with its look; the one you used before goes to the garage");

const Feature keepVehicleFeature = {.settings = settings, .frame = frame};
