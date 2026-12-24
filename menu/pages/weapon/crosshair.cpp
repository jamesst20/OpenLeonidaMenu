#include "weapon/crosshair.hpp"

using namespace ol;

const char *const crosshairNames[] = {
    "Game",       "None",    "Dot",    "Simple",          "Pistol",
    "Automatic",  "Shotgun", "Sniper", "Rocket launcher", "Grenade launcher",
    "Centre dot", nullptr,
};
int32_t crosshair; /* 0 leaves it to the game */

namespace {

constexpr uint32_t styles[] = {
    textKeyOf("None"),
    textKeyOf("Dot"),
    textKeyOf("Simple"),
    textKeyOf("Pistol"),
    textKeyOf("Auto"),
    textKeyOf("Shotgun"),
    textKeyOf("Sniper"),
    textKeyOf("Rocket_Launcher"),
    textKeyOf("Grenade_Launcher"),
    textKeyOf("Center"),
};

static_assert(count(styles) == 10, "one for each name after the first");

/* What a kind of weapon has. */
struct Crosshairs {
    uint32_t normal;
    uint32_t firstPerson; /* or 0 when that is the same */
};

/* Where the game keeps them, or 0. */
uintptr_t crosshairsOf(Weapon weapon) {
    auto *const find = menu::addresses::weaponFind.function<uintptr_t(Weapon weapon)>();
    const uintptr_t item = find ? find(weapon) : 0;
    const uintptr_t kind = item ? memory::readPointer(item + menu::values::weaponKind.get()) : 0;
    const uintptr_t data = kind ? memory::readPointer(kind + menu::values::weaponKindData.get()) : 0;
    return data ? data + menu::values::weaponCrosshairs.get() : 0;
}

/* The weapon that has another one now, and what it had. */
Weapon changed;
Crosshairs own;
uint32_t applied;

void giveBack() {
    if (changed != Weapon::None) {
        memory::write<Crosshairs>(crosshairsOf(changed), own);
        changed = Weapon::None;
    }
}

void frame() {
    constexpr uint32_t framesBetween = 6;
    if (crosshair == 0) {
        giveBack();
        return;
    }
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    const uint32_t style = styles[crosshair - 1];
    const Weapon weapon = Player::current().inventory().currentWeapon();
    if (weapon == changed && style == applied) {
        return;
    }
    giveBack();
    if (const uintptr_t place = crosshairsOf(weapon)) {
        own = memory::read<Crosshairs>(place);
        memory::write<Crosshairs>(place, {.normal = style, .firstPerson = style});
        changed = weapon;
        applied = style;
    }
}

constexpr Setting settings[] = {
    {"crosshair", crosshair, crosshairNames, 0},
};

} // namespace

const Feature crosshairFeature = {.settings = settings, .frame = frame};
