#include "check.hpp"
#include "game.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

struct Data {
    uint32_t normal;
    uint32_t firstPerson;
};

struct Kind {
    const Data *data;
};

struct Item {
    const Kind *kind;
};

constexpr uint32_t dot = textKeyOf("Dot");

Weapon held;
Data pistol;
Data rifle;
const Kind kinds[] = {{.data = &pistol}, {.data = &rifle}};
const Item items[] = {{.kind = &kinds[0]}, {.kind = &kinds[1]}};

uintptr_t findWeapon(Weapon weapon) {
    if (weapon == Weapon::None) {
        return 0;
    }
    return reinterpret_cast<uintptr_t>(&items[weapon == Weapon::KloseK17 ? 0 : 1]);
}

void openWeapons() {
    test::start();
    pistol = {.normal = 1, .firstPerson = 0};
    rifle = {.normal = 2, .firstPerson = 3};
    test::put(menu::addresses::weaponFind, findWeapon);
    test::put(menu::values::weaponKind, 0);
    test::put(menu::values::weaponKindData, 0);
    test::put(menu::values::weaponCrosshairs, 0);
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { std::memcpy(context->args[2].p, &held, sizeof held); });
    held = Weapon::KloseK17;
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::select("Crosshair style"));
}

} // namespace

TEST(changesTheCrosshairOfTheHeldWeaponOnly) {
    openWeapons();
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    test::frames(10);
    CHECK_EQUAL(pistol.normal, dot);
    CHECK_EQUAL(pistol.firstPerson, dot);
    CHECK_EQUAL(rifle.normal, 2);

    held = Weapon::Duke556;
    test::frames(10);
    CHECK_EQUAL(pistol.normal, 1);
    CHECK_EQUAL(pistol.firstPerson, 0);
    CHECK_EQUAL(rifle.normal, dot);

    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(rifle.normal, 2);
    CHECK_EQUAL(rifle.firstPerson, 3);
}
