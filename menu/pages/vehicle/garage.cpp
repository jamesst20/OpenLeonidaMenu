#include "vehicle/garage.hpp"

#include "vehicle/saved_car.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

constexpr IntRange banks = {.min = 1, .max = 10, .step = 1, .initial = 1};
constexpr IntRange slots = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t bank;
int32_t slot;
SavedCar cars[banks.max * slots.max];

SavedCar &chosen() {
    return cars[((bank - 1) * slots.max) + slot - 1];
}

void writeChosen(TextWriter &out) {
    const SavedCar &car = chosen();
    const VehicleInfo *info = infoOf(car.model());
    if (car.isEmpty()) {
        out.append("Empty");
    } else {
        out.append(info ? nameOf(*info) : "A vehicle");
    }
}

void save() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        chosen().save(vehicle);
        showHelp("Vehicle saved.");
    } else {
        showHelp("Get in a vehicle first.");
    }
}

void spawn() {
    static VehiclePart room[mostWornParts];
    const SavedCar &car = chosen();
    if (car.isEmpty()) {
        showHelp("This slot is empty.");
    } else {
        spawnVehicle(car.model(), {}, car.parts(room));
    }
}

/* --- Settings -------------------------------------------------------------------------------- */

/* One for each vehicle: garage0 to garage99. */
struct Keys {
    char text[count(cars)][12] = {};

    constexpr Keys() {
        for (int32_t i = 0; i < count(cars); i++) {
            char *out = text[i];
            for (const char *name = "garage"; *name; name++) {
                *out++ = *name;
            }
            if (i >= 10) {
                *out++ = static_cast<char>('0' + (i / 10));
            }
            *out = static_cast<char>('0' + (i % 10));
        }
    }
};

constexpr Keys keys;

template <typename T, T... i> struct Settings {
    // NOLINTNEXTLINE(readability-identifier-naming): a constant, which the linter does not see in a template
    static constexpr Setting table[] = {
        {"garage_bank", bank, banks},
        {"garage_slot", slot, slots},
        {keys.text[i], cars[i].numbers()}...,
    };
};

using AllSettings = __make_integer_seq<Settings, int32_t, count(cars)>;

constexpr Item items[] = {
    Section("Slots (10 banks of 10)"),
    Number("Garage bank", bank, banks).about("10 banks with 10 slots each: room for 100 vehicles"),
    Number("Garage slot", slot, slots),
    Info("In this slot", writeChosen),
    Action("Save current car here", save)
        .needs(needs<Vehicle::partNeeds>)
        .about("Keeps the model and its parts in the menu settings; replaces what is there"),
    Action("Spawn saved car", spawn).needs(needs<vehicleNeeds, Vehicle::partNeeds>),
    Action("Clear this slot", [] { chosen().clear(); }),
};

} // namespace

const Feature garageFeature = {.settings = AllSettings::table};

const Page garagePage = {.title = "Garage Menu", .items = items};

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
