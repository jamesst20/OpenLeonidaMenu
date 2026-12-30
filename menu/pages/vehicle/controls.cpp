#include "vehicle/devices.hpp"
#include "vehicle/rainbow_neon.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

bool doorsOpen;
int32_t door; /* 0 for all, or its number */
int32_t doorAction;
bool locked;
int32_t windowAction;
int32_t lights; /* index into lightNames */
int32_t indicators;
bool engineOn;
bool alarm;
bool siren;
bool sirenMuted;

/* --- Doors and windows ----------------------------------------------------------------------- */

constexpr const char *doorActions[] = {"Open", "Shut", "Break off", nullptr};
constexpr const char *windowActions[] = {"Roll down", "Roll up", "Smash", "Remove glass", nullptr};

void changeDoors() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (doorsOpen) {
        devices::openDoors(vehicle);
    } else {
        devices::shutDoors(vehicle);
    }
}

void useDoor() {
    constexpr NativeId natives[] = {
        menu::natives::vehicleOpenDoor,
        menu::natives::vehicleShutDoor,
        menu::natives::vehicleBreakDoor,
    };
    const Vehicle vehicle = Player::current().lastVehicle();
    for (int32_t i = 0; i < devices::doors; i++) {
        if (door == 0 || door == i + 1) {
            natives[doorAction].call(vehicle, i, 0, 0);
        }
    }
}

void useWindows() {
    constexpr void (*actions[])(const Vehicle &vehicle) = {
        devices::lowerWindows,
        devices::raiseWindows,
        devices::smashWindows,
        devices::removeWindows,
    };
    actions[windowAction](Player::current().lastVehicle());
}

/* --- Lights ---------------------------------------------------------------------------------- */

constexpr const char *lightNames[] = {"Auto", "Off", "On", "Full beam", nullptr};
constexpr int32_t lightsOn = 2;
constexpr int32_t fullBeam = 3;

namespace indicator {

constexpr int32_t hazards = 1;
constexpr int32_t left = 2;
constexpr const char *names[] = {"Off", "Hazards", "Left", "Right", nullptr};

} // namespace indicator

bool isOtherSide;

/* Only one side can be on, so the hazard lights take turns. */
void applyIndicators(const Entity &vehicle, bool on) {
    constexpr int32_t rightSide = 0;
    constexpr int32_t leftSide = 1;
    const bool isLeft = indicators == indicator::left || (indicators == indicator::hazards && isOtherSide);
    menu::natives::vehicleIndicator.call(vehicle, isLeft ? rightSide : leftSide, false, 0);
    menu::natives::vehicleIndicator.call(vehicle, isLeft ? leftSide : rightSide, on, 0);
}

/* --- Neon ------------------------------------------------------------------------------------ */

int32_t neon; /* in neonNames */

/* --- What stays on --------------------------------------------------------------------------- */

void applyEngine(const Entity &entity, bool on) {
    const Vehicle vehicle = entity.asVehicle();
    if (on) {
        vehicle.startEngine();
    } else {
        vehicle.letEngineStop();
    }
}

bool areIndicatorsSet;

void setLights(const Vehicle &vehicle, int32_t choice) {
    menu::natives::vehicleSetLights.call(vehicle, choice == fullBeam ? lightsOn : choice);
    menu::natives::vehicleSetFullBeam.call(vehicle, choice == fullBeam);
}

/* Only once for a choice and a vehicle, so that the player can still use the light switch of the game. */
void updateLights(const Vehicle &vehicle) {
    static Vehicle lit;
    static int32_t set;
    if (vehicle != lit) {
        if (lit && set != 0) {
            setLights(lit, 0);
        }
        lit = vehicle;
        set = 0;
    }
    if (vehicle && set != lights) {
        setLights(vehicle, lights);
        set = lights;
    }
}

EntitySwitch switches[] = {
    {locked, [](const Entity &vehicle, bool on) { devices::lock(vehicle.asVehicle(), on); }},
    {engineOn, applyEngine},
    {alarm, [](const Entity &vehicle, bool on) { devices::setAlarm(vehicle.asVehicle(), on); }},
    {siren, [](const Entity &vehicle, bool on) { menu::natives::vehicleSiren.call(vehicle, on); }},
    {sirenMuted, [](const Entity &vehicle, bool on) { menu::natives::vehicleMuteSiren.call(vehicle, on); }},
    {areIndicatorsSet, applyIndicators},
};

void frame() {
    constexpr uint32_t hazardFrames = 20;
    const Vehicle vehicle = Player::current().lastVehicle();
    areIndicatorsSet = indicators != 0;
    for (EntitySwitch &each : switches) {
        each.update(vehicle);
    }
    updateLights(vehicle);
    if (indicators == indicator::hazards && frameNumber() % hazardFrames == 0 && vehicle) {
        isOtherSide = !isOtherSide;
        applyIndicators(vehicle, true);
    }
    rainbowNeon::update(vehicle);
}

void writeDoor(TextWriter &out) {
    if (door == 0) {
        out.write("All doors");
    } else {
        out.write("Door {1}", door);
    }
}

constexpr IntRange doorRange = {.min = 0, .max = devices::doors, .step = 1, .initial = 0};

constexpr const OffsetId *doorNeeds =
    needs<menu::natives::vehicleOpenDoor, menu::natives::vehicleShutDoor, menu::natives::vehicleBreakDoor>;

constexpr Item neonItems[] = {
    Choice("Neon underglow", neon, devices::neonNames)
        .color(devices::neonColorOf)
        .onChange([] { devices::setNeon(Player::current().lastVehicle(), neon); })
        .needs(needs<Vehicle::partNeeds>)
        .about("A part of the vehicle: it stays until you choose Off"),
    Choice("Rainbow neon", rainbowNeon::speed, rainbowNeon::speedNames)
        .needs(needs<menu::natives::light>)
        .about("Lights under the vehicle that change colour; it needs no neon"),
};

constexpr Item doorAndLightItems[] = {
    Toggle("Open doors", doorsOpen)
        .onChange(changeDoors)
        .needs(doorNeeds)
        .about("Opens all doors; switching it off shuts them"),
    Number("Which door", door, doorRange).shows(writeDoor).needs(doorNeeds).about("The row below works on this one"),
    Choice("Door", doorAction, doorActions)
        .onConfirm(useDoor)
        .needs(doorNeeds)
        .about("Cross does this with the door chosen above"),
    Toggle("Lock doors", locked).needs(needs<menu::natives::vehicleLock>).about("Nobody can get in from outside"),
    Choice("All windows", windowAction, windowActions)
        .onConfirm(useWindows)
        .needs(needs<menu::natives::vehicleLowerWindows, menu::natives::vehicleRaiseWindow>)
        .about("Cross does this with all windows"),
    Choice("Lights", lights, lightNames)
        .needs(needs<menu::natives::vehicleSetLights, menu::natives::vehicleSetFullBeam>)
        .about("You can still change them with the game's own controls"),
    Choice("Indicators", indicators, indicator::names)
        .needs(needs<menu::natives::vehicleIndicator>)
        .about("Hazards flashes on both sides"),
    Toggle("Keep engine on", engineOn)
        .needs(needs<natives::vehicleKeepEngine>)
        .about("The engine goes on when you get out"),
    Toggle("Alarm", alarm)
        .needs(needs<menu::natives::vehicleStartAlarm, menu::natives::vehicleSetAlarm>)
        .about("Goes off until you switch it off"),
    Toggle("Siren", siren).needs(needs<menu::natives::vehicleSiren>).about("For vehicles that have one"),
    Toggle("Mute siren", sirenMuted)
        .needs(needs<menu::natives::vehicleMuteSiren>)
        .about("The lights stay on without the sound"),
};

} // namespace

void showNeon(const Page & /*page*/) {
    neon = devices::neonOf(Player::current().lastVehicle());
}

const Feature controlsFeature = {.frame = frame};

const Rows neonRows = neonItems;
const Rows doorAndLightRows = doorAndLightItems;
