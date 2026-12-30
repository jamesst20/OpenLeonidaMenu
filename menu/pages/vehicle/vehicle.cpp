#include "vehicle/vehicle.hpp"

#include "common/bring_vehicle.hpp"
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
#include "vehicle/vehicle_card.hpp"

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

constexpr Item quickFixItems[] = {
    Action("Repair vehicle", repair)
        .foundBy("fix car")
        .needs(needs<Vehicle::repairNeeds>)
        .about("The vehicle you are in, or the last one, is as good as new"),
    Action("Flip upright", [] { putUpright(vehicleToFix()); })
        .needs(needs<uprightNeeds>)
        .about("Puts your vehicle back on its wheels"),
};

constexpr Item getVehicleItems[] = {
    Submenu("All vehicles", spawnPage)
        .foundBy("spawn cars")
        .icon(icons::carSport)
        .about("Every vehicle of the game, by kind"),
    Submenu("Ready-made versions", looksPage)
        .icon(icons::carSport)
        .about("Vehicles with the colours and parts that the game gives them"),
    Submenu("Standout vehicles", standoutsPage)
        .icon(icons::carSport)
        .about("The one-of-a-kind vehicles of the game, by the names it gives them"),
    Toggle("Fly a UFO", ufoOn)
        .onChange(switchUfo)
        .needs(needs<ufoNeeds>)
        .about("A helicopter that looks like a UFO; all helicopters are silent while you have it"),
    Choice("Disguise my vehicle", disguise::choice, disguise::names)
        .needs(needs<disguise::needs>)
        .about("It looks like this object, but drives as always"),
    Number("Disguise height", disguise::height, disguise::heightRange, " cm")
        .partOf([] { return disguise::choice != 0; })
        .needs(needs<disguise::needs>)
        .about("Moves the object up or down until it looks right"),
};

constexpr Item personalVehicleItems[] = {
    Action("Make this my personal vehicle", personal::choose)
        .with(&lastVehicleCard)
        .foundBy("car")
        .needs(needs<personalNeeds>)
        .about("Marks your vehicle on the map, so that you can bring it to you"),
    Action("Bring my personal vehicle", personal::bring)
        .with(&personal::cardSource)
        .needs(needs<personalNeeds, bringVehicleNeeds>)
        .about("Puts it on a free place near you; when it is gone, you get the same one anew"),
    Action("Forget my personal vehicle", personal::forget)
        .with(&personal::cardSource)
        .needs(needs<personalNeeds>)
        .about("Removes the mark; the vehicle stays where it is"),
};

constexpr Item customizeItems[] = {
    Submenu("Parts", customizePage).icon(icons::wrench).about("Wheels, bodywork, lights, windows and small things"),
    Submenu("Paint", paintPage).icon(icons::toolbox).about("Colours, finishes and the paints of the garages"),
    Submenu("Stance & wheels", stancePage).about("How high it is, and how its wheels stand"),
    Submenu("Engine sound", engineSoundPage).shows(writeEngineSound).about("Your vehicle sounds like another one"),
};

constexpr Item plateItems[] = {
    Choice("Plate text", plate::choice, Names::asTheyAre(plate::texts))
        .onConfirm(plate::useChoice)
        .needs(needs<plateNeeds>)
        .about("Cross puts it on the plates of your vehicle"),
    Action("Write my own plate", plate::typeOwn)
        .needs(needs<plateNeeds, typingNeeds>)
        .about("Up to 8 letters and digits, for the vehicle you used last"),
    Action("Random plate", plate::useRandom)
        .needs(needs<menu::natives::vehicleRandomPlate>)
        .about("Any letters and digits"),
};

constexpr Item maxOutItems[] = {
    Toggle("Max performance", maxPerformance)
        .needs(needs<Vehicle::partNeeds>)
        .about("The best brakes, gearbox, turbo and nitrous while you drive; then it gets its own back"),
    Action("Max out vehicles nearby", maxOutNearby)
        .foundBy("cars chrome")
        .needs(needs<Vehicle::partNeeds, nearbyNeeds>)
        .about("The best parts and chrome for all other vehicles within 40 m"),
};

constexpr Item cleanVehicleItems[] = {
    Action("Repair the engine", [] { vehicleToFix().repairEngine(); })
        .foundBy("fix")
        .needs(needs<Vehicle::engineNeeds>)
        .about("Only the engine: dents stay"),
    Action("Refill fuel & charger", [] { vehicleToFix().setFuel(1.0F); })
        .needs(needs<natives::vehicleSetFuel>)
        .about("A full tank or battery"),
    Action("Wash", wash).needs(needs<natives::vehicleWash>).about("Takes off all dirt"),
    Number("Dirt", dirt, dirtRange, "%")
        .onChange(setDirt)
        .needs(needs<menu::natives::vehicleSetDirt>)
        .about("How dirty your vehicle is"),
};

} // namespace

const Rows quickFixRows = quickFixItems;
const Rows getVehicleRows = getVehicleItems;
const Rows personalVehicleRows = personalVehicleItems;
const Rows customizeRows = customizeItems;
const Rows plateRows = plateItems;
const Rows maxOutRows = maxOutItems;
const Rows cleanVehicleRows = cleanVehicleItems;
