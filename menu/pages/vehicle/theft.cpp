#include "vehicle/theft.hpp"

#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"

using namespace ol;

bool noTracker;
bool opensLocked;

namespace {

/* --- Trackers -------------------------------------------------------------------------------- */

constexpr PartSlot tracker = static_cast<PartSlot>(textKeyOf("tracker"));

bool isMade(const Vehicle &vehicle) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Entity &made : madeEntities()) {
        if (made == vehicle) {
            return true;
        }
    }
    return false;
}

/* Expensive models have one, also when the menu made the vehicle, and nobody is to look for that. */
void removeTracker() {
    constexpr uint32_t framesBetween = 30;
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    const Vehicle vehicle = Player::current().vehicle();
    if (vehicle && (noTracker || isMade(vehicle))) {
        vehicle.takeOff(tracker);
    }
}

/* --- Locks ----------------------------------------------------------------------------------- */

/* How the game keeps the player from taking a vehicle. */
struct Barriers {
    uint32_t lock = 0; /* or 0 when it is open */
    bool noEntry = false;
    bool noPrompt = false;
    bool sealed = false;
    bool needsHack = false; /* before its engine starts */

    [[nodiscard]] bool isAny() const { return lock != 0 || noEntry || noPrompt || sealed || needsHack; }
};

struct OpenedVehicle {
    Vehicle vehicle;
    Barriers barriers; /* what it had */
};

constexpr uint32_t sealedLock = 20;

bool isShut(uint32_t lock) {
    constexpr uint32_t breakIn = 7; /* to be hacked, or entered through a window */
    constexpr uint32_t shut[] = {2, 3, breakIn, 8, 10, sealedLock};
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const uint32_t each : shut) {
        if (lock == each) {
            return true;
        }
    }
    return false;
}

constexpr uintptr_t flagsPlace = 0x10;
constexpr uint32_t hackBit = 19;

bool hasFlag(uintptr_t data, uint32_t bit) {
    return data && (memory::read<uint32_t>(data + flagsPlace) >> bit & 1U) != 0;
}

/* The game has no function for this one. */
void setNeedsHack(const Vehicle &vehicle, bool on) {
    if (const uintptr_t data = dataOf(vehicle, menu::addresses::vehicleSeal)) {
        const auto flags = memory::read<uint32_t>(data + flagsPlace);
        constexpr uint32_t mask = 1U << hackBit;
        memory::write<uint32_t>(data + flagsPlace, on ? flags | mask : flags & ~mask);
    }
}

Barriers barriersOf(const Vehicle &vehicle) {
    constexpr uint32_t noEntryBit = 27;
    constexpr uint32_t sealBit = 13;
    const uintptr_t riders = dataOf(vehicle, addresses::vehicleRiders);
    const uintptr_t prompts = dataOf(vehicle, menu::addresses::entityPrompts);
    const uintptr_t seal = dataOf(vehicle, menu::addresses::vehicleSeal);
    const auto lock = riders ? memory::read<uint32_t>(riders + menu::values::vehicleLockState.get()) : 0;
    return {
        .lock = isShut(lock) ? lock : 0,
        .noEntry = hasFlag(riders, noEntryBit),
        .noPrompt = prompts && memory::read<uint8_t>(prompts + menu::values::promptAllowed.get()) == 0,
        .sealed = lock == sealedLock && hasFlag(seal, sealBit),
        .needsHack = hasFlag(seal, hackBit),
    };
}

void setBarriers(const OpenedVehicle &opened, bool on) {
    constexpr uint32_t openLock = 1;
    const auto &[vehicle, barriers] = opened;
    if (barriers.lock != 0) {
        menu::natives::vehicleLock.call(vehicle, on ? barriers.lock : openLock);
    }
    if (barriers.noEntry) {
        menu::natives::vehicleAllowEntry.call(vehicle, !on);
    }
    if (barriers.noPrompt) {
        menu::natives::entityAllowPrompt.call(vehicle, !on);
    }
    /* The lock seals it by itself. */
    if (barriers.sealed || (on && barriers.lock == sealedLock)) {
        menu::natives::vehicleSetSeal.call(vehicle, on && barriers.sealed);
    }
    if (barriers.needsHack) {
        setNeedsHack(vehicle, on);
    }
}

FixedList<OpenedVehicle, 24> openedVehicles;

/* The game may lock one again, also in another way. */
void remember(const OpenedVehicle &now) {
    for (OpenedVehicle &opened : openedVehicles) {
        if (opened.vehicle == now.vehicle) {
            Barriers &all = opened.barriers;
            all.lock = now.barriers.lock != 0 ? now.barriers.lock : all.lock;
            all.noEntry |= now.barriers.noEntry;
            all.noPrompt |= now.barriers.noPrompt;
            all.sealed |= now.barriers.sealed;
            all.needsHack |= now.barriers.needsHack;
            return;
        }
    }
    if (openedVehicles.isFull()) {
        setBarriers(openedVehicles[0], true);
        openedVehicles.remove(0);
    }
    openedVehicles.add(now);
}

void open(const Entity &entity) {
    const OpenedVehicle now = {.vehicle = entity.asVehicle(), .barriers = barriersOf(entity.asVehicle())};
    if (now.barriers.isAny()) {
        remember(now);
        setBarriers(now, false);
    }
}

/* What the player drives stays open. */
void forget(const Vehicle &vehicle) {
    for (int32_t i = 0; i < openedVehicles.size(); i++) {
        if (openedVehicles[i].vehicle == vehicle) {
            openedVehicles.remove(i);
            return;
        }
    }
}

void updateLocks() {
    constexpr uint32_t framesBetween = 8;
    constexpr float reach = 12.0F; /* metres */
    if (!opensLocked) {
        for (const OpenedVehicle &opened : openedVehicles) {
            setBarriers(opened, true);
        }
        openedVehicles.clear();
        return;
    }
    if (frameNumber() % framesBetween == 0 && !Player::current().vehicle()) {
        eachNear(EntityKind::Vehicle, reach, open);
    }
}

void frame() {
    removeTracker();
    updateLocks();
}

constexpr Events events = {.vehicleEntered = forget};

constexpr Setting settings[] = {
    {"remove_tracker", noTracker, false},
    {"open_locked_cars", opensLocked, false},
};

} // namespace

void removeNearbyTrackers() {
    constexpr float reach = 150.0F;
    static int32_t removed;
    removed = 0;
    const auto remove = [](const Entity &entity) {
        const Vehicle vehicle = entity.asVehicle();
        if (vehicle.partIn(tracker)) {
            vehicle.takeOff(tracker);
            removed++;
        }
    };
    eachNear(EntityKind::Vehicle, reach, remove);
    if (const Vehicle own = Player::current().vehicle()) {
        remove(own);
    }
    if (removed != 0) {
        showHelp("The trackers are gone.");
    } else {
        showProblem("No vehicle near you has a tracker.");
    }
}

const Feature theftFeature = {.settings = settings, .frame = frame, .events = &events};
