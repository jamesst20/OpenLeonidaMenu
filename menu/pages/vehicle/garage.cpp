#include "vehicle/garage.hpp"

#include "common/saved_list.hpp"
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

void spawn(int32_t place) {
    static VehiclePart room[mostWornParts];
    getVehicle(cars[place].model(), {}, cars[place].parts(room), cars[place].plateText());
}

bool hasVehicle() {
    if (!Player::current().lastVehicle()) {
        showProblem("Get in a vehicle first.");
        return false;
    }
    return true;
}

void write(TextWriter &out, int32_t place) {
    const VehicleInfo *const info = infoOf(cars[place].model());
    out.append(info ? RowText(Name{nameOf(*info)}) : "A vehicle");
}

constinit SavedList<count(cars)> list({
    .useName = "Get it",
    .saveName = "Save the vehicle I have now",
    .saveAbout = "Keeps it with its parts and paint in the settings of the menu",
    .use = spawn,
    .save = [](int32_t place) { cars[place].save(Player::current().lastVehicle()); },
    .clear = [](int32_t place) { cars[place].clear(); },
    .isEmpty = [](int32_t place) { return cars[place].isEmpty(); },
    .canSave = hasVehicle,
    .write = write,
    .useNeeds = needs<vehicleNeeds, Vehicle::partNeeds>,
    .saveNeeds = needs<Vehicle::partNeeds>,
});

VehicleCard cardOf(const Item &row) {
    const int32_t place = SavedSlots::slotOf(row);
    return {.model = place >= 0 ? cars[place].model() : VehicleModel::None};
}

constexpr Page savedVehiclesPage = {
    .title = "Saved vehicles",
    .items = list.rows(),
    .opened = [](const Page & /*page*/) { list.open(); },
    .picture = [](const Item &row) { return cardOf(row).picture(); },
    .facts = [](PictureFacts &out, const Item &row) { cardOf(row).write(out); },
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
        {keys.text[i], cars[i].numbers()}...,
        {nameKeys.text[i], list.name(i)}...,
        {plateKeys.text[i], cars[i].plateText().letters}...,
    };
};

using AllSettings = __make_integer_seq<Settings, int32_t, count(cars)>;

constexpr Item savedItem = Submenu("Saved vehicles", savedVehiclesPage)
                               .foundBy("garage cars")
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

const Feature garageFeature = {.settings = AllSettings::table};

const Rows savedVehicleRows = savedItems;

const Page garagePage = {.title = "Which saved vehicles", .items = bankItems};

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
