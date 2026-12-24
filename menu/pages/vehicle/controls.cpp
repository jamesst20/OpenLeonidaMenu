#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

constexpr int32_t doors = 6;

bool doorsOpen;
int32_t door; /* 0 for all, or its number */
int32_t doorAction;
bool locked;
int32_t windowAction;
int32_t lights; /* as the game wants it */
int32_t indicators;
bool engineOn;
bool alarm;
bool siren;
bool sirenMuted;

/* --- Doors and windows ----------------------------------------------------------------------- */

constexpr const char *doorActions[] = {"Open", "Shut", "Break off", nullptr};
constexpr const char *windowActions[] = {"Roll down", "Roll up", "Smash", "Remove glass", nullptr};

/* How the natives for one door or window are called. */
void callPart(const NativeId &native, const Vehicle &vehicle, int32_t part) {
    native.call(vehicle, part, 0, 0);
}

void shutDoors(const Vehicle &vehicle) {
    for (int32_t i = 0; i < doors; i++) {
        callPart(menu::natives::vehicleShutDoor, vehicle, i);
    }
}

void changeDoors() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (doorsOpen) {
        openDoors(vehicle);
    } else {
        shutDoors(vehicle);
    }
}

void useDoor() {
    constexpr NativeId natives[] = {
        menu::natives::vehicleOpenDoor,
        menu::natives::vehicleShutDoor,
        menu::natives::vehicleBreakDoor,
    };
    const Vehicle vehicle = Player::current().lastVehicle();
    for (int32_t i = 0; i < doors; i++) {
        if (door == 0 || door == i + 1) {
            callPart(natives[doorAction], vehicle, i);
        }
    }
}

void useWindows() {
    constexpr int32_t windows = 12;
    constexpr NativeId natives[] = {
        menu::natives::vehicleLowerWindows, /* for all of them */
        menu::natives::vehicleRaiseWindow,
        menu::natives::vehicleSmashWindow,
        menu::natives::vehicleRemoveWindow,
    };
    const Vehicle vehicle = Player::current().lastVehicle();
    if (windowAction == 0) {
        natives[0].call(vehicle);
        return;
    }
    for (int32_t i = 0; i < windows; i++) {
        natives[windowAction].call(vehicle, i);
    }
}

/* --- Lights ---------------------------------------------------------------------------------- */

constexpr const char *lightNames[] = {"Auto", "Off", "On", nullptr};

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

constexpr PartSlot neonSlots[] = {PartSlot::FrontNeonColour, PartSlot::SideNeonColour, PartSlot::RearNeonColour};
constexpr int32_t neonSides = count(neonSlots);
constexpr const char *neonNames[] = {
    "Off", "White", "Purple", "Blue", "Red", "Hot pink", "Gold", "Cyan", "Orange", "Green", "Yellow", "Mint", nullptr,
};
constexpr uint32_t neonParts[][neonSides] = {
    {},
    {0x2a18a730, 0x469fdd01, 0x6ca7e944},
    {0x3526364f, 0x924557af, 0x2ec0e71f},
    {0x43ab09b5, 0x7de955b9, 0x175266e7},
    {0x4b582ef5, 0x7f011fa7, 0x3ff528df},
    {0x785f13e4, 0x7ea2cfd7, 0x36ab438a},
    {0xab153b59, 0x7da1fd65, 0xa1b65bc9},
    {0xc2ae7761, 0x0e175337, 0xd680a1a0},
    {0xc93e3450, 0x0e648f6f, 0x81764a1e},
    {0xd5457b3f, 0xe811a2df, 0xe33799d5},
    {0xeab7c4e7, 0x677c080c, 0xadf26b77},
    {0xfebad218, 0xc95f128b, 0x592e305f},
};
static_assert(count(neonNames) == count(neonParts) + 1, "one name for each colour");

int32_t neon; /* in neonNames */

void changeNeon() {
    const Vehicle vehicle = Player::current().lastVehicle();
    for (int32_t i = 0; i < neonSides; i++) {
        if (neon == 0) {
            vehicle.takeOff(neonSlots[i]);
        } else {
            vehicle.fit({.id = neonParts[neon][i], .slot = neonSlots[i]});
        }
    }
}

void showNeon(const Page & /*page*/) {
    const uint32_t side = Player::current().lastVehicle().partIn(PartSlot::SideNeonColour).id;
    neon = 0;
    for (int32_t i = 1; i < count(neonParts); i++) {
        if (neonParts[i][1] == side) {
            neon = i;
        }
    }
}

/* --- What stays on --------------------------------------------------------------------------- */

void applyLock(const Entity &vehicle, bool on) {
    constexpr int32_t unlockedState = 1;
    constexpr int32_t lockedState = 2;
    menu::natives::vehicleLock.call(vehicle, on ? lockedState : unlockedState);
}

void applyEngine(const Entity &entity, bool on) {
    const Vehicle vehicle = entity.asVehicle();
    if (on) {
        vehicle.startEngine();
    } else {
        vehicle.letEngineStop();
    }
}

void applyAlarm(const Entity &vehicle, bool on) {
    if (!on) {
        menu::natives::vehicleSetAlarm.call(vehicle, false);
    } else if (!menu::natives::vehicleAlarmOn.call<bool>(vehicle)) {
        menu::natives::vehicleStartAlarm.call(vehicle);
    }
}

bool areLightsSet;
bool areIndicatorsSet;

void applyLights(const Entity &vehicle, bool on) {
    menu::natives::vehicleSetLights.call(vehicle, on ? lights : 0);
}

EntitySwitch switches[] = {
    {locked, applyLock},
    {engineOn, applyEngine},
    {alarm, applyAlarm},
    {siren, [](const Entity &vehicle, bool on) { menu::natives::vehicleSiren.call(vehicle, on); }},
    {sirenMuted, [](const Entity &vehicle, bool on) { menu::natives::vehicleMuteSiren.call(vehicle, on); }},
    {areLightsSet, applyLights},
    {areIndicatorsSet, applyIndicators},
};

void frame() {
    constexpr uint32_t hazardFrames = 20;
    const Vehicle vehicle = Player::current().lastVehicle();
    areLightsSet = lights != 0;
    areIndicatorsSet = indicators != 0;
    for (EntitySwitch &each : switches) {
        each.update(vehicle);
    }
    if (indicators == indicator::hazards && frameNumber() % hazardFrames == 0 && vehicle) {
        isOtherSide = !isOtherSide;
        applyIndicators(vehicle, true);
    }
}

constexpr IntRange doorRange = {.min = 0, .max = doors, .step = 1, .initial = 0};

constexpr const OffsetId *doorNeeds =
    needs<menu::natives::vehicleOpenDoor, menu::natives::vehicleShutDoor, menu::natives::vehicleBreakDoor>;

constexpr Item items[] = {
    Section("Doors"),
    Toggle("Open doors", doorsOpen).onChange(changeDoors).needs(doorNeeds),
    Number("Door (0 = all)", door, doorRange).needs(doorNeeds),
    Choice("Door", doorAction, doorActions).onConfirm(useDoor).needs(doorNeeds),
    Toggle("Lock doors", locked).needs(needs<menu::natives::vehicleLock>),
    Section("Windows"),
    Choice("All windows", windowAction, windowActions)
        .onConfirm(useWindows)
        .needs(needs<menu::natives::vehicleLowerWindows, menu::natives::vehicleRaiseWindow>),
    Section("Lights"),
    Choice("Lights", lights, lightNames).needs(needs<menu::natives::vehicleSetLights>),
    Choice("Indicators", indicators, indicator::names).needs(needs<menu::natives::vehicleIndicator>),
    Choice("Neon underglow", neon, neonNames).onChange(changeNeon).needs(needs<Vehicle::partNeeds>),
    Section("Engine, alarm, siren"),
    Toggle("Keep engine on", engineOn).needs(needs<natives::vehicleKeepEngine>),
    Toggle("Alarm", alarm).needs(needs<menu::natives::vehicleStartAlarm, menu::natives::vehicleSetAlarm>),
    Toggle("Siren", siren).needs(needs<menu::natives::vehicleSiren>),
    Toggle("Mute siren", sirenMuted).needs(needs<menu::natives::vehicleMuteSiren>),
};

} // namespace

void openDoors(const Vehicle &vehicle) {
    for (int32_t i = 0; i < doors; i++) {
        callPart(menu::natives::vehicleOpenDoor, vehicle, i);
    }
}

const Feature controlsFeature = {.frame = frame};

const Page controlsPage = {.title = "Vehicle Controls", .items = items, .opened = showNeon};
