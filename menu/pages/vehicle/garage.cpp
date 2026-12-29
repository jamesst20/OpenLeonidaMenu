#include "vehicle/garage.hpp"

#include "common/slot_changes.hpp"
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
SlotChanges changes;

int32_t chosenPlace() {
    return ((bank - 1) * slots.max) + slot - 1;
}

SavedCar &chosen() {
    return cars[chosenPlace()];
}

const char *nameOfSlot(int32_t place) {
    const VehicleInfo *info = infoOf(cars[place].model());
    if (cars[place].isEmpty()) {
        return "Empty";
    }
    if (names[place][0] != '\0') {
        return names[place];
    }
    return info ? nameOf(*info) : "A vehicle";
}

void writeChosen(TextWriter &out) {
    out.append(nameOfSlot(chosenPlace()));
}

void save() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
    } else if (changes.canSave(chosen().isEmpty(), chosenPlace())) {
        chosen().save(vehicle);
        showHelp("Vehicle saved.");
    }
}

void clear() {
    if (changes.canClear(chosen().isEmpty(), chosenPlace())) {
        chosen().clear();
        names[chosenPlace()][0] = '\0';
        showHelp("The slot is empty now.");
    }
}

void spawn(const SavedCar &car) {
    static VehiclePart room[mostWornParts];
    if (car.isEmpty()) {
        showProblem("This slot is empty.");
    } else {
        spawnVehicle(car.model(), {}, car.parts(room));
    }
}

/* --- A row for each slot --------------------------------------------------------------------- */

constexpr const OffsetId *spawnNeeds = needs<vehicleNeeds, Vehicle::partNeeds>;

char labels[count(cars)][sizeof(SlotName)];

constexpr SlotKeys<banks.max> bankNames("Bank ", 1);
constexpr SlotKeys<count(cars)> slotIds("slot_", 1); /* they stay whatever is in the slots */

struct SlotRows {
    Item items[count(cars) + banks.max];

    constexpr SlotRows() {
        int32_t used = 0;
        for (int32_t i = 0; i < count(cars); i++) {
            if (i % slots.max == 0) {
                items[used++] = Section(bankNames.text[i / slots.max]);
            }
            items[used++] = Action(labels[i], [](const Item &item) { spawn(item.context<SavedCar>()); })
                                .with(&cars[i])
                                .id(slotIds.text[i])
                                .needs(spawnNeeds);
        }
    }
};
constexpr SlotRows slotRows;

constexpr Page allCarsPage = {
    .title = "All saved cars",
    .items = slotRows.items,
    .opened =
        [](const Page & /*page*/) {
            for (int32_t i = 0; i < count(cars); i++) {
                setSlotLabel(labels[i], nameOfSlot(i));
            }
        },
    .hasFixedRows = true,
};

void writeChosenRow(TextWriter &out) {
    out.append("all_saved_cars/", slotIds.text[chosenPlace()]);
}

/* --- Settings -------------------------------------------------------------------------------- */

constexpr SlotKeys<count(cars)> keys("garage");
constexpr SlotKeys<count(cars)> nameKeys("garage_name");

template <typename T, T... i> struct Settings {
    // NOLINTNEXTLINE(readability-identifier-naming): a constant, which the linter does not see in a template
    static constexpr Setting table[] = {
        {"garage_bank", bank, banks},
        {"garage_slot", slot, slots},
        {keys.text[i], cars[i].numbers()}...,
        {nameKeys.text[i], names[i]}...,
    };
};

using AllSettings = __make_integer_seq<Settings, int32_t, count(cars)>;

constexpr Item garageItems[] = {
    Number("Garage bank", bank, banks).about("10 banks with 10 slots each: room for 100 vehicles"),
    Number("Garage slot", slot, slots),
    Info("In this slot", writeChosen),
    Action("Save current car here", save)
        .needs(needs<Vehicle::partNeeds>)
        .about("Keeps the model and its parts in the menu settings; asks before it replaces another"),
    Action("Spawn saved car", [] { spawn(chosen()); })
        .needs(spawnNeeds)
        .addedAs(writeChosenRow)
        .about("Triangle adds this slot to the wheel and the like; it stays when you choose another"),
    Action("Name this slot", [] { typeSlotName(names[chosenPlace()]); })
        .needs(needs<typingNeeds>)
        .about("The slot shows this name instead of the vehicle's"),
    Action("Clear this slot", clear),
    Submenu("All saved cars", allCarsPage).about("Every slot in one list, to spawn or to add with Triangle"),
};

} // namespace

const Feature garageFeature = {.settings = AllSettings::table};

const Rows garageRows = garageItems;

const Page garagePage = {.title = "Choose from my garage", .items = garageItems};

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
    return {.model = car.model(), .parts = car.parts(room)};
}

void writeGarageSlot(TextWriter &out) {
    writeChosen(out);
}
