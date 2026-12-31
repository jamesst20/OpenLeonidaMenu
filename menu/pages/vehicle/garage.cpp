#include "vehicle/garage.hpp"

#include "common/bring_vehicle.hpp"
#include "common/game_marks.hpp"
#include "common/saved_list.hpp"
#include "vehicle/kept_car.hpp"
#include "vehicle/partner_seat.hpp"
#include "vehicle/saved_car.hpp"
#include "vehicle/vehicle.hpp"
#include "vehicle/vehicle_card.hpp"

using namespace ol;

namespace {

constexpr IntRange banks = {.min = 1, .max = 10, .step = 1, .initial = 1};
constexpr IntRange slots = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t bank;
int32_t slot;
SavedCar cars[banks.max * slots.max];

/* --- Those that are out ------------------------------------------------------------------------ */

/* The vehicle of a saved slot. The menu keeps the game from removing it, so what the player left in it stays. */
struct CarOutside {
    KeptCar car;
    int32_t mark = 0;      /* on the map, or 0: the game does not always give one */
    bool isMarked = false; /* whether the game was asked for it */

    /* One of another model is not what was saved. */
    [[nodiscard]] Vehicle vehicle() const {
        const int32_t slot = car.slot();
        const Vehicle found = car.vehicle();
        if (slot < 0 || !found || static_cast<VehicleModel>(found.model()) != cars[slot].model()) {
            return {};
        }
        return found;
    }
};

CarOutside outside[5]; /* each one stays loaded */
int32_t ordered;       /* the slot whose vehicle is loading */

bool isWreck(const Vehicle &vehicle) {
    return natives::entityHealth.isKnown() && vehicle.health() <= 0;
}

CarOutside *outsideOf(int32_t slot) {
    for (CarOutside &each : outside) {
        if (each.car.slot() == slot) {
            return &each;
        }
    }
    return nullptr;
}

CarOutside *outsideOf(const Vehicle &vehicle) {
    for (CarOutside &each : outside) {
        if (vehicle && each.vehicle() == vehicle) {
            return &each;
        }
    }
    return nullptr;
}

Vehicle vehicleOf(int32_t slot) {
    const CarOutside *const found = outsideOf(slot);
    return found ? found->vehicle() : Vehicle();
}

/* Whether it is out and no wreck. */
bool drives(int32_t slot) {
    const Vehicle vehicle = vehicleOf(slot);
    return vehicle && !isWreck(vehicle);
}

void removeMark(CarOutside &each) {
    if (each.mark != 0) {
        menu::natives::markRemove.call(&each.mark);
    }
    each.mark = 0;
    each.isMarked = false;
}

void addMark(CarOutside &each, const Vehicle &vehicle) {
    constexpr uint32_t style = markStyles::personalVehicle;
    each.isMarked = true;
    if (!areKnown(needs<savedVehicleNeeds>)) {
        return;
    }
    each.mark = menu::natives::markAddFor.call<int32_t>(style, vehicle, style, 0, Handle{}, 0);
    if (each.mark != 0) {
        menu::natives::markName.call(each.mark, style);
    }
}

/* It is no longer the one of a slot. */
void forget(CarOutside &each) {
    removeMark(each);
    each.car.clear();
}

/* The same, and the game may remove it. */
void letGo(CarOutside &each) {
    const Vehicle vehicle = each.car.vehicle();
    if (vehicle && each.car.isOurs() && areKnown(needs<Entity::keepNeeds>)) {
        vehicle.letGo();
    }
    forget(each);
}

/* One that is gone gives its place away only when another one needs it: the game may just not have it in the world now,
 * as the player is far away. */
CarOutside *freePlace() {
    if (CarOutside *const free = outsideOf(-1)) {
        return free;
    }
    for (CarOutside &each : outside) {
        if (const Vehicle vehicle = each.vehicle(); !vehicle || isWreck(vehicle)) {
            letGo(each);
            return &each;
        }
    }
    return nullptr;
}

void lookAfter(int32_t slot, const Vehicle &vehicle) {
    bool isOurs = isMadeByMenu(vehicle);
    if (CarOutside *const same = outsideOf(vehicle)) {
        isOurs = same->car.isOurs();
        forget(*same); /* it may have been the one of another slot */
    }
    if (CarOutside *const before = outsideOf(slot)) {
        letGo(*before);
    }
    CarOutside *const place = freePlace();
    if (!place) {
        showProblem("Five of your vehicles are out already, so the menu does not look after this one.");
        return;
    }
    place->car.set(slot, vehicle, isOurs);
}

void updateOutside() {
    constexpr uint32_t second = 30; /* frames */
    if (pacedFrames() % second != 0) {
        return;
    }
    for (CarOutside &each : outside) {
        const Vehicle vehicle = each.vehicle();
        if (!vehicle) {
            removeMark(each);
            continue;
        }
        if (!vehicle.isFromMission() && areKnown(needs<natives::entityKeep>)) {
            vehicle.keep(); /* also again, as a script may have let go of it */
            each.car.setOurs();
        }
        if (!each.isMarked) {
            addMark(each, vehicle);
        }
    }
}

/* --- What the rows do -------------------------------------------------------------------------- */

void arrived(const Vehicle &vehicle) {
    if (static_cast<VehicleModel>(vehicle.model()) == cars[ordered].model()) { /* it may have been replaced meanwhile */
        lookAfter(ordered, vehicle);
    }
}

void bring(int32_t slot) {
    static VehiclePart room[mostWornParts];
    if (drives(slot)) {
        const Vehicle vehicle = vehicleOf(slot);
        if (Player::current().vehicle() == vehicle) {
            showProblem("You sit in it.");
        } else if (areKnown(needs<bringVehicleNeeds>)) {
            bringVehicle(vehicle);
        } else {
            showProblem("This version of the game cannot do that");
        }
        return;
    }
    const SavedCar &car = cars[slot];
    if (getVehicle(car.model(), {}, car.parts(room), car.plateText(), arrived)) {
        ordered = slot;
    }
}

/* Tells the player when there is none. */
Vehicle findOutside(int32_t slot) {
    const Vehicle vehicle = vehicleOf(slot);
    if (!vehicle) {
        showProblem("It is not in the world now. Get a new one first.");
    }
    return vehicle;
}

void goTo(int32_t slot) {
    constexpr Vec3 beside = {.x = 3.0F};
    const Vehicle vehicle = findOutside(slot);
    if (vehicle && Player::current().vehicle() == vehicle) {
        showProblem("You sit in it.");
    } else if (vehicle && !Player::teleport(vehicle.position() + beside, Arrival::Nearby)) {
        showProblem("You cannot go there now.");
    }
}

void setWaypoint(int32_t slot) {
    if (const Vehicle vehicle = findOutside(slot)) {
        const Vec3 position = vehicle.position();
        menu::natives::setWaypoint.call(position.x, position.y, position.z, 0);
        showHelp("The waypoint is where it stands now.");
    }
}

void putAway(int32_t slot) {
    const Vehicle vehicle = findOutside(slot);
    if (!vehicle) {
        return;
    }
    if (!outsideOf(slot)->car.isOurs()) { /* the game counts those that the menu keeps as from a mission too */
        showProblem("A mission needs it.");
    } else if (partnerSeat::isIn(vehicle) || !vehicle.remove()) {
        showProblem("Not while you or your partner sit in it.");
    } else {
        forget(*outsideOf(slot));
        showHelp("It is put away and stays saved.");
    }
}

constexpr SavedAct acts[] = {
    {.name = "Go to it", .run = goTo, .needs = needs<Player::teleportNeeds, natives::entityPosition>},
    {.name = "Set waypoint", .run = setWaypoint, .needs = needs<menu::natives::setWaypoint, natives::entityPosition>},
    {.name = "Put away", .run = putAway, .needs = needs<Entity::removeNeeds>},
};

bool hasVehicle() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
    } else if (vehicle.model() == 0) {
        showProblem("This vehicle cannot be saved.");
    }
    return vehicle && vehicle.model() != 0;
}

bool isNew() {
    if (outsideOf(Player::current().lastVehicle())) {
        showProblem("It is saved already. Replace saves its new look.");
        return false;
    }
    return true;
}

void clear(int32_t slot) {
    if (CarOutside *const found = outsideOf(slot)) {
        letGo(*found);
    }
    cars[slot].clear();
}

void write(TextWriter &out, int32_t slot) {
    const VehicleInfo *const info = infoOf(cars[slot].model());
    out.append(info ? RowText(Name{nameOf(*info)}) : "A vehicle");
}

void writeUse(TextWriter &out, int32_t slot) {
    out.write(drives(slot) ? "Bring it" : "Get a new one");
}

constinit SavedList<count(cars)> list({
    .useName = "Bring it",
    .saveName = "Keep this vehicle",
    .saveAbout = "The one you are in or used last; what is in it stays while the game runs",
    .about = "Left and right: go to it, set a waypoint, put it away, replace it and more",
    .acts = acts,
    .use = bring,
    .save = [](int32_t slot) { cars[slot].save(Player::current().lastVehicle()); },
    .saved = [](int32_t slot) { lookAfter(slot, Player::current().lastVehicle()); },
    .clear = clear,
    .isEmpty = [](int32_t slot) { return cars[slot].isEmpty(); },
    .canSave = hasVehicle,
    .canSaveNew = isNew,
    .write = write,
    .writeUse = writeUse,
    .useNeeds = needs<vehicleNeeds, Vehicle::partNeeds>,
    .saveNeeds = needs<Vehicle::partNeeds>,
});

VehicleCard cardOf(const Item &row) {
    const int32_t slot = SavedSlots::slotOf(row);
    if (slot < 0) {
        return {};
    }
    const Vehicle vehicle = vehicleOf(slot);
    return vehicle ? VehicleCard::of(vehicle) : VehicleCard{.model = cars[slot].model()};
}

/* Where it is takes the place of what kind it is. */
void writeFacts(PictureFacts &out, const Item &row) {
    cardOf(row).write(out);
    const int32_t slot = SavedSlots::slotOf(row);
    const Vehicle vehicle = slot >= 0 ? vehicleOf(slot) : Vehicle();
    if (vehicle && isWreck(vehicle)) {
        ShownWriter(out.caption).write("Wrecked");
    } else if (vehicle) {
        ShownWriter(out.caption).write("{1} m away", static_cast<int32_t>(Player::current().distanceTo(vehicle)));
    }
}

constexpr Page savedVehiclesPage = {
    .title = "Saved vehicles",
    .items = list.rows(),
    .opened = [](const Page & /*page*/) { list.open(); },
    .picture = [](const Item &row) { return cardOf(row).picture(); },
    .facts = writeFacts,
    .hasFixedRows = true,
};

void writeChosen(TextWriter &out) {
    list.write(out, ((bank - 1) * slots.max) + slot - 1);
}

/* --- Settings -------------------------------------------------------------------------------- */

constexpr SlotKeys<count(cars)> keys("garage");
constexpr SlotKeys<count(cars)> nameKeys("garage_name");
constexpr SlotKeys<count(cars)> plateKeys("garage_plate");

template <typename T, T... i> struct Settings {
    // NOLINTNEXTLINE(readability-identifier-naming): a constant, which the linter does not see in a template
    static constexpr Setting table[] = {
        {"garage_bank", bank, banks},
        {"garage_slot", slot, slots},
        {"garage_out0", outside[0].car.numbers()},
        {"garage_out1", outside[1].car.numbers()},
        {"garage_out2", outside[2].car.numbers()},
        {"garage_out3", outside[3].car.numbers()},
        {"garage_out4", outside[4].car.numbers()},
        {keys.text[i], cars[i].numbers()}...,
        {nameKeys.text[i], list.name(i)}...,
        {plateKeys.text[i], cars[i].plateText().letters}...,
    };
};

using AllSettings = __make_integer_seq<Settings, int32_t, count(cars)>;

constexpr Item savedItem = Submenu("Saved vehicles", savedVehiclesPage)
                               .foundBy("garage cars personal")
                               .id("all_saved_cars")
                               .about("With their parts and paint, also after a restart");

constexpr Item savedItems[] = {savedItem};

constexpr Item bankItems[] = {
    Number("Bank", bank, banks).about("The guards use one bank: 10 of your vehicles, in the order you saved them"),
    Number("Slot", slot, slots).about("The vehicle of the bank that comes first"),
    Info("In this slot", writeChosen).about("The first vehicle that your guards take"),
    savedItem,
};

} // namespace

const Feature garageFeature = {
    .settings = AllSettings::table,
    .init =
        [] {
            for (CarOutside &each : outside) {
                each.mark = 0;
                each.isMarked = false;
                if (each.car.isFromEarlierGame() || each.car.slot() >= count(cars)) {
                    each.car.clear();
                }
            }
        },
    .frame = updateOutside,
    .stop =
        [] {
            for (CarOutside &each : outside) {
                removeMark(each);
                each.isMarked = true; /* the next menu asks for its own */
            }
            return true;
        },
};

const Rows savedVehicleRows = savedItems;

const Page garagePage = {.title = "Which saved vehicles", .items = bankItems};

bool isSavedVehicle(const Vehicle &vehicle) {
    return outsideOf(vehicle) && !isWreck(vehicle);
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
