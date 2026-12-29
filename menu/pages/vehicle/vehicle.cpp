#include "vehicle/vehicle.hpp"

#include "vehicle/customize.hpp"
#include "vehicle/disguise.hpp"
#include "vehicle/engine_sound.hpp"
#include "vehicle/garage.hpp"
#include "vehicle/handling.hpp"
#include "vehicle/personal.hpp"
#include "vehicle/plate.hpp"
#include "vehicle/stance.hpp"
#include "vehicle/tuning.hpp"
#include "vehicle/ufo.hpp"

using namespace ol;

namespace {

int32_t dirt; /* percent */

/* The player's vehicle, or the last one. Says so when there is none. */
Vehicle vehicleToFix() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (!vehicle) {
        showProblem("Get in a vehicle first.");
    }
    return vehicle;
}

void repair() {
    if (const Vehicle vehicle = vehicleToFix()) {
        repairVehicle(vehicle);
    }
}

void wash() {
    dirt = 0;
    vehicleToFix().wash();
}

void setDirt() {
    menu::natives::vehicleSetDirt.call(Player::current().lastVehicle(), static_cast<float>(dirt) / 100.0F);
}

constexpr IntRange dirtRange = {.min = 0, .max = 100, .step = 10, .initial = 0};

constexpr Item items[] = {
    Submenu("Spawn Vehicle", spawnPage).icon(icons::carSport),
    Submenu("Game Ready Vehicles", looksPage)
        .icon(icons::carSport)
        .about("Vehicles with the colours and parts that the game gives them"),
    Submenu("Spawn Options Menu", spawnOptionsPage).icon(icons::toolbox),
    Submenu("Garage Menu", garagePage).icon(icons::carSide),
    Submenu("Customize", customizePage).icon(icons::wrench),
    Submenu("Paint", paintPage).icon(icons::toolbox),
    Submenu("Stance & Wheels", stancePage),
    Submenu("Handling", handlingPage),
    Submenu("Vehicle Controls", controlsPage),
    Submenu("Driving", drivingPage),
    Submenu("Protection", protectionPage).icon(icons::truck),
    Submenu("Extras", extrasPage),
    Submenu("Towing", towingPage),
    Section("Quick fixes"),
    Action("Repair vehicle", repair).needs(needs<Vehicle::repairNeeds>),
    Action("Fix engine", [] { vehicleToFix().repairEngine(); })
        .needs(needs<Vehicle::engineNeeds>)
        .about("Only the engine: dents stay"),
    Action("Refill fuel & charger", [] { vehicleToFix().setFuel(1.0F); }).needs(needs<natives::vehicleSetFuel>),
    Action("Flip upright", [] { putUpright(vehicleToFix()); })
        .needs(needs<uprightNeeds>)
        .about("Puts your vehicle back on its wheels"),
    Action("Wash", wash).needs(needs<natives::vehicleWash>),
    Number("Dirt (%)", dirt, dirtRange).onChange(setDirt).needs(needs<menu::natives::vehicleSetDirt>),
    Section("Personal vehicle"),
    Action("Make this my personal vehicle", personal::choose)
        .needs(needs<personalNeeds>)
        .about("Marks your vehicle on the map, so that you can bring it to you"),
    Action("Bring my personal vehicle", personal::bring)
        .needs(needs<personalNeeds, natives::entityMove, natives::vehicleOnGround>)
        .about("Puts it 5 m in front of you; when it is gone, also after a restart, you get the same one anew"),
    Action("Forget my personal vehicle", personal::forget)
        .needs(needs<personalNeeds>)
        .about("Removes the mark; the vehicle stays where it is"),
    Section("License plate"),
    Choice("Plate text", plate::choice, plate::texts)
        .onConfirm(plate::useChoice)
        .needs(needs<plateNeeds>)
        .about("Cross puts it on the plates of your vehicle"),
    Action("Write my own plate", plate::typeOwn)
        .needs(needs<plateNeeds, typingNeeds>)
        .about("Up to 8 letters and digits, for the vehicle you used last"),
    Action("Random plate", plate::useRandom).needs(needs<menu::natives::vehicleRandomPlate>),
    Section("Tuning & look"),
    Toggle("Max performance", maxPerformance)
        .needs(needs<Vehicle::partNeeds>)
        .about("The best brakes, gearbox and turbo while you drive; then it gets its own back"),
    Submenu("Engine sound", engineSoundPage).shows(writeEngineSound).about("Your vehicle sounds like another one"),
    Action("Max out nearby cars (chrome)", maxOutNearby)
        .needs(needs<Vehicle::partNeeds, nearbyNeeds>)
        .about("The best parts and chrome for all other vehicles within 40 m"),
    Section("Something else to fly"),
    Toggle("Fly a UFO", ufoOn)
        .onChange(switchUfo)
        .needs(needs<ufoNeeds>)
        .about("A helicopter that looks like a UFO; all helicopters are silent while you have it"),
    Section("Something else to drive"),
    Choice("Disguise my vehicle", disguise::choice, disguise::names)
        .needs(needs<disguise::needs>)
        .about("It looks like this object, but drives as always"),
    Number("Disguise height (cm)", disguise::height, disguise::heightRange)
        .partOf([] { return disguise::choice != 0; })
        .needs(needs<disguise::needs>)
        .about("Moves the object up or down until it looks right"),
};

} // namespace

const Page vehiclePage = {.title = "Vehicle Menu", .items = items};
