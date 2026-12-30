#include "vehicle/soft_body.hpp"
#include "vehicle/vehicle.hpp"

#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"

using namespace ol;

namespace {

int32_t strength;
bool othersToo;

constexpr const char *strengthNames[] = {"Off", "x2", "x4", "x10", nullptr};
constexpr float withstands[] = {1.0F, 0.5F, 0.25F, 0.1F}; /* of what the body does normally */
static_assert(count(strengthNames) == count(withstands) + 1, "one value for each name");

constexpr float reach = 60.0F; /* metres to the others */

struct SoftVehicle {
    Vehicle vehicle;
    float before = 0.0F;
    float now = 0.0F;
};

FixedList<SoftVehicle, 32> softVehicles;
int32_t usedStrength;

/* 0 when it is not known. */
float firmnessOf(const Entity &vehicle) {
    constexpr uintptr_t place = 0x274;
    const uintptr_t body = dataOf(vehicle, menu::addresses::vehicleBody);
    return body ? memory::read<float>(body + place) : 0.0F;
}

void setFirmness(const Vehicle &vehicle, float value) {
    menu::natives::vehicleCrumple.call(vehicle, value);
}

SoftVehicle *find(const Vehicle &vehicle) {
    for (SoftVehicle &each : softVehicles) {
        if (each.vehicle == vehicle) {
            return &each;
        }
    }
    return nullptr;
}

void soften(const Entity &entity) {
    constexpr float least = 0.1F; /* the game takes nothing below */
    const Vehicle vehicle = entity.asVehicle();
    const float now = firmnessOf(vehicle);
    SoftVehicle *const known = find(vehicle);
    if (now <= 0.0F || (known && known->now == now) || (!known && softVehicles.isFull())) {
        return;
    }
    const float wanted = now * withstands[usedStrength];
    const SoftVehicle changed = {.vehicle = vehicle, .before = now, .now = wanted > least ? wanted : least};
    setFirmness(vehicle, changed.now);
    if (known) {
        *known = changed;
    } else {
        softVehicles.add(changed);
    }
}

/* Not when the game has changed it since. */
void giveBack(const SoftVehicle &soft) {
    if (firmnessOf(soft.vehicle) == soft.now) {
        setFirmness(soft.vehicle, soft.before);
    }
}

bool staysSoft(const Vehicle &vehicle, const Player &player) {
    constexpr float farther = 20.0F; /* so that one at the edge does not change all the time */
    return vehicle && (vehicle == player.vehicle() || (othersToo && vehicle.distanceTo(player) < reach + farther));
}

void frame() {
    constexpr uint32_t framesBetween = 10;
    const int32_t wanted = softBody::isOn() ? strength : 0;
    if (wanted != usedStrength) {
        for (const SoftVehicle &soft : softVehicles) {
            giveBack(soft);
        }
        softVehicles.clear();
        usedStrength = wanted;
    }
    if (usedStrength == 0 || frameNumber() % framesBetween != 0) {
        return;
    }
    const Player player = Player::current();
    for (int32_t i = softVehicles.size() - 1; i >= 0; i--) {
        if (!staysSoft(softVehicles[i].vehicle, player)) {
            giveBack(softVehicles[i]);
            softVehicles.remove(i);
        }
    }
    if (const Vehicle own = player.vehicle()) {
        soften(own);
    }
    if (othersToo) {
        eachNear(EntityKind::Vehicle, reach, soften);
    }
}

constexpr Setting settings[] = {
    {"extreme_crash_damage", strength, strengthNames, 0},
    {"extreme_crash_damage_others", othersToo, false},
};

constexpr auto needed = listOf<menu::natives::vehicleCrumple, menu::addresses::vehicleBody, addresses::entityObject>;

constexpr Item items[] = {
    Choice("Extreme crash damage", strength, strengthNames)
        .foundBy("car deformation crumple dents")
        .needs(needs<needed>)
        .disabledFor([] { return noVisualDamage ? "Turn off \"No visual damage\" first" : nullptr; })
        .about("How much more your vehicle is dented and crushed in a crash"),
    Toggle("Also vehicles around me", othersToo)
        .partOf([] { return strength != 0; })
        .foundBy("extreme crash damage others")
        .needs(needs<needed, nearbyNeeds>)
        .about("Those within 60 m are just as soft"),
};

} // namespace

/* With both on, such as from a hotkey, there is no visual damage. */
bool softBody::isOn() {
    return strength != 0 && !noVisualDamage;
}

const Rows softBodyRows = items;
const Feature softBodyFeature = {.settings = settings, .frame = frame};
