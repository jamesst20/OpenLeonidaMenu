#include "vehicle/garage.hpp"

#include "common/slot_names.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

/* A vehicle and all that it wears, as numbers for the settings: the two halves of its model, then the parts. */
class SavedCar {
  public:
    static constexpr int32_t partsStart = 2;

    constexpr List<uint32_t> numbers() { return numbers_; }

    [[nodiscard]] bool isEmpty() const { return model() == VehicleModel::None; }

    [[nodiscard]] VehicleModel model() const {
        return static_cast<VehicleModel>((uint64_t{numbers_[1]} << 32U) | numbers_[0]);
    }

    void clear() {
        for (uint32_t &number : numbers_) {
            number = 0;
        }
    }

    void save(const Vehicle &vehicle) {
        VehiclePart room[mostWornParts];
        clear();
        numbers_[0] = static_cast<uint32_t>(vehicle.model());
        numbers_[1] = static_cast<uint32_t>(vehicle.model() >> 32U);
        int32_t used = partsStart;
        for (const VehiclePart &part : vehicle.parts(room)) {
            numbers_[used++] = part.id;
        }
    }

    [[nodiscard]] List<VehiclePart> parts(List<VehiclePart> room) const {
        int32_t used = 0;
        for (int32_t i = partsStart; i < count(numbers_); i++) {
            if (const VehiclePart part = partOf(numbers_[i])) {
                room[used++] = part;
            }
        }
        return {room.begin(), used};
    }

  private:
    uint32_t numbers_[partsStart + mostWornParts] = {};
};

constexpr IntRange banks = {.min = 1, .max = 10, .step = 1, .initial = 1};
constexpr IntRange slots = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t bank;
int32_t slot;
SavedCar cars[banks.max * slots.max];
SlotName names[count(cars)];

int32_t chosenPlace() {
    return ((bank - 1) * slots.max) + slot - 1;
}

SavedCar &chosen() {
    return cars[chosenPlace()];
}

void writeChosen(TextWriter &out) {
    const SavedCar &car = chosen();
    const VehicleInfo *info = infoOf(car.model());
    if (car.isEmpty()) {
        out.append("Empty");
    } else if (const char *name = names[chosenPlace()]; *name != '\0') {
        out.append(name);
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

void clear() {
    chosen().clear();
    names[chosenPlace()][0] = '\0';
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

constexpr Item items[] = {
    Section("Slots (10 banks of 10)"),
    Number("Garage bank", bank, banks).about("10 banks with 10 slots each: room for 100 vehicles"),
    Number("Garage slot", slot, slots),
    Info("In this slot", writeChosen),
    Action("Save current car here", save)
        .needs(needs<Vehicle::partNeeds>)
        .about("Keeps the model and its parts in the menu settings; replaces what is there"),
    Action("Spawn saved car", spawn).needs(needs<vehicleNeeds, Vehicle::partNeeds>),
    Action("Name this slot", [] { typeSlotName(names[chosenPlace()]); })
        .needs(needs<typingNeeds>)
        .about("The slot shows this name instead of the vehicle's"),
    Action("Clear this slot", clear),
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
