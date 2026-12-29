#include "vehicle/devices.hpp"

using namespace ol;

namespace devices {

namespace {

/* How the natives for one door or window are called. */
void callParts(const NativeId &native, const Vehicle &vehicle, int32_t parts) {
    for (int32_t i = 0; i < parts; i++) {
        native.call(vehicle, i, 0, 0);
    }
}

constexpr int32_t windows = 12;

void breakPart(const Vehicle &vehicle, uint32_t part) {
    menu::natives::vehicleBreak.call(vehicle, part, 1.0F, 1, 0, 0, 0, 0);
}

constexpr PartSlot neonSlots[] = {PartSlot::FrontNeonColour, PartSlot::SideNeonColour, PartSlot::RearNeonColour};
constexpr int32_t neonSides = count(neonSlots);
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

} // namespace

void openDoors(const Vehicle &vehicle) {
    callParts(menu::natives::vehicleOpenDoor, vehicle, doors);
}

void shutDoors(const Vehicle &vehicle) {
    callParts(menu::natives::vehicleShutDoor, vehicle, doors);
}

void lock(const Vehicle &vehicle, bool on) {
    constexpr int32_t unlockedState = 1;
    constexpr int32_t lockedState = 2;
    menu::natives::vehicleLock.call(vehicle, on ? lockedState : unlockedState);
}

void lowerWindows(const Vehicle &vehicle) {
    menu::natives::vehicleLowerWindows.call(vehicle);
}

void raiseWindows(const Vehicle &vehicle) {
    callParts(menu::natives::vehicleRaiseWindow, vehicle, windows);
}

void smashWindows(const Vehicle &vehicle) {
    callParts(menu::natives::vehicleSmashWindow, vehicle, windows);
}

void removeWindows(const Vehicle &vehicle) {
    callParts(menu::natives::vehicleRemoveWindow, vehicle, windows);
}

void burstTyres(const Vehicle &vehicle) {
    constexpr uint32_t tyres = 0x85be39be;
    breakPart(vehicle, tyres);
}

void wreckBody(const Vehicle &vehicle) {
    constexpr uint32_t bodyParts[] = {0xdd48ef5e, 0x87c4912b, 0xbf7dcc43, 0x7570e9f7};
    for (const uint32_t part : bodyParts) {
        breakPart(vehicle, part);
    }
}

void setAlarm(const Vehicle &vehicle, bool on) {
    if (!on) {
        menu::natives::vehicleSetAlarm.call(vehicle, false);
    } else if (!menu::natives::vehicleAlarmOn.call<bool>(vehicle)) {
        menu::natives::vehicleStartAlarm.call(vehicle);
    }
}

const char *const neonNames[] = {
    "Off", "White", "Purple", "Blue", "Red", "Hot pink", "Gold", "Cyan", "Orange", "Green", "Yellow", "Mint", nullptr,
};
static_assert(count(neonNames) == count(neonParts) + 1, "one name for each colour");

uint32_t neonColorOf(const Item &choice) {
    const int32_t color = *choice.choice().index;
    return color == 0 ? noColor : colorOf(partOf(neonParts[color][0]));
}

void setNeon(const Vehicle &vehicle, int32_t color) {
    for (int32_t i = 0; i < neonSides; i++) {
        if (color == 0) {
            vehicle.takeOff(neonSlots[i]);
        } else {
            vehicle.fit({.id = neonParts[color][i], .slot = neonSlots[i]});
        }
    }
}

int32_t neonOf(const Vehicle &vehicle) {
    const uint32_t side = vehicle.partIn(PartSlot::SideNeonColour).id;
    for (int32_t i = 1; i < count(neonParts); i++) {
        if (neonParts[i][1] == side) {
            return i;
        }
    }
    return 0;
}

} // namespace devices
