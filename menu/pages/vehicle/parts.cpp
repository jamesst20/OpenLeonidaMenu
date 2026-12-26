#include "vehicle/vehicle.hpp"

#include "common/common.hpp"

/* The parts that fit the vehicle: one page with the slots, and one for each slot with its parts. */

using namespace ol;

namespace {

struct Slot {
    const char *name;
    PartSlot slot;
};

constexpr Slot slots[] = {
    {.name = "Engine", .slot = PartSlot::Engine},
    {.name = "Boat engine", .slot = PartSlot::BoatEngine},
    {.name = "Turbo", .slot = PartSlot::Induction},
    {.name = "Transmission", .slot = PartSlot::Transmission},
    {.name = "Boost", .slot = PartSlot::Boost},
    {.name = "Brakes", .slot = PartSlot::Brakes},
    {.name = "Suspension", .slot = PartSlot::Suspension},
    {.name = "Paint", .slot = PartSlot::Respray},
    {.name = "Paint finish", .slot = PartSlot::PaintType},
    {.name = "Trim", .slot = PartSlot::BodyTrim},
    {.name = "Livery", .slot = PartSlot::Livery},
    {.name = "Stripes", .slot = PartSlot::Stripes},
    {.name = "Rims", .slot = PartSlot::Rims},
    {.name = "Rear rims", .slot = PartSlot::RearRims},
    {.name = "Rim size", .slot = PartSlot::RimSize},
    {.name = "Rim colour", .slot = PartSlot::RimColour},
    {.name = "Tyres", .slot = PartSlot::Tyres},
    {.name = "Calipers", .slot = PartSlot::Calipers},
    {.name = "Body kit", .slot = PartSlot::BodyKit},
    {.name = "Front bumper", .slot = PartSlot::FrontBumper},
    {.name = "Rear bumper", .slot = PartSlot::RearBumper},
    {.name = "Bull bars", .slot = PartSlot::Bullbars},
    {.name = "Splitter", .slot = PartSlot::Splitter},
    {.name = "Skirts", .slot = PartSlot::Skirts},
    {.name = "Diffuser", .slot = PartSlot::Diffuser},
    {.name = "Exhaust", .slot = PartSlot::Exhaust},
    {.name = "Bonnet", .slot = PartSlot::Bonnet},
    {.name = "Intakes", .slot = PartSlot::Intakes},
    {.name = "Grill", .slot = PartSlot::Grill},
    {.name = "Wings", .slot = PartSlot::Wings},
    {.name = "Mirrors", .slot = PartSlot::Mirrors},
    {.name = "Roof", .slot = PartSlot::Roof},
    {.name = "Roof rack", .slot = PartSlot::RoofRack},
    {.name = "Spoiler", .slot = PartSlot::Spoiler},
    {.name = "Boot", .slot = PartSlot::Boot},
    {.name = "Truck bed", .slot = PartSlot::Truckbed},
    {.name = "Handlebars", .slot = PartSlot::Handlebars},
    {.name = "Windshield", .slot = PartSlot::Windshield},
    {.name = "Front fairing", .slot = PartSlot::FrontFairing},
    {.name = "Rear fairing", .slot = PartSlot::RearFairing},
    {.name = "Fuel tank", .slot = PartSlot::FuelTank},
    {.name = "Headlights", .slot = PartSlot::Headlights},
    {.name = "Front neon", .slot = PartSlot::FrontNeonColour},
    {.name = "Side neon", .slot = PartSlot::SideNeonColour},
    {.name = "Rear neon", .slot = PartSlot::RearNeonColour},
    {.name = "Window tint", .slot = PartSlot::WindowTint},
    {.name = "Horn", .slot = PartSlot::Horn},
    {.name = "Steering wheel", .slot = PartSlot::SteeringWheel},
    {.name = "Seats", .slot = PartSlot::Seats},
    {.name = "Roll cage", .slot = PartSlot::Rollcage},
    {.name = "License plate", .slot = PartSlot::PlateDesign},
};

constexpr int32_t mostShown = 200; /* in one slot */

Vehicle vehicle; /* the one that the pages are about */
VehiclePart room[mostFittingParts];
List<VehiclePart> fitting;

Item slotItems[count(slots) + 1];
char slotLabels[count(slots)][48];
Page slotPages[count(slots)];

Item partItems[mostShown + 1];
char partLabels[mostShown][56];

bool isStillThere() {
    if (vehicle && vehicle == Player::current().lastVehicle()) {
        return true;
    }
    showHelp("This was for another vehicle. Go back and open the page again.");
    return false;
}

void fit(const Item &item) {
    if (isStillThere()) {
        vehicle.fit(item.context<VehiclePart>());
    }
}

void takeOff(const Item &item) {
    if (isStillThere()) {
        vehicle.takeOff(item.context<Slot>().slot);
    }
}

int32_t fittingIn(PartSlot slot) {
    int32_t found = 0;
    for (const VehiclePart &part : fitting) {
        found += part.slot == slot ? 1 : 0;
    }
    return found;
}

void openSlot(const Page &page) {
    const auto number = static_cast<int32_t>(&page - slotPages);
    const Slot &slot = slots[number];
    int32_t used = 0;
    for (const VehiclePart &part : fitting) {
        if (part.slot != slot.slot || used >= mostShown) {
            continue;
        }
        TextWriter label(partLabels[used]);
        if (const char *const name = nameOf(part)) {
            label.append(name);
        } else {
            label.append(slot.name, " ", used + 1);
        }
        partItems[used] = Action(partLabels[used], fit).with(&part).needs(needs<Vehicle::partNeeds>);
        used++;
    }
    partItems[used++] = Action("Take it off", takeOff).icon(icons::cross).with(&slot).needs(needs<Vehicle::partNeeds>);
    slotPages[number].items = {partItems, used};
}

void openParts(const Page & /*page*/) {
    vehicle = Player::current().lastVehicle();
    fitting = {};
    int32_t used = 0;
    if (vehicle && areKnown(needs<Vehicle::partNeeds>)) {
        fitting = vehicle.fittingParts(room);
    }
    for (int32_t i = 0; i < count(slots); i++) {
        const int32_t found = fittingIn(slots[i].slot);
        if (found == 0) {
            continue;
        }
        TextWriter(slotLabels[i]).append(slots[i].name, " (", found, ")");
        slotPages[i] = {.title = slots[i].name, .opened = openSlot};
        slotItems[used++] = Submenu(slotLabels[i], slotPages[i]);
    }
    if (used == 0) {
        slotItems[used++] = Info("No parts found", [](TextWriter &out) { out.append("Get in a vehicle"); });
    }
    partsPage.items = {slotItems, used};
}

} // namespace

Page partsPage = {.title = "Parts and paint", .opened = openParts};
