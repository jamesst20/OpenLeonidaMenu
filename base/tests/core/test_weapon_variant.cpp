#include "check.hpp"
#include "fake_variants.hpp"

/* Special weapons, from a table like the game's. */

using namespace ol;
using test::FakeVariants;

TEST(findsTheSpecialWeapons) {
    test::startWithoutHud();
    FakeVariants fake;
    fake.addOrdinary(10, Weapon::KloseK17);
    fake.add(20, Weapon::KloseK17, "Klose K17 Night Hawk");
    fake.add(30, Weapon::Basketball, "");
    fake.add(40, Weapon::KloseK17, "Not there");
    fake.unloadLast();

    WeaponVariant room[mostWeaponVariants];
    const List<const WeaponVariant> found = weaponVariants(room);
    CHECK_EQUAL(found.size(), 2);
    CHECK_EQUAL(found[0].id, 20);
    CHECK(found[0].weapon == Weapon::KloseK17);
    CHECK_EQUAL(nameOf(found[0]), "Klose K17 Night Hawk");
    CHECK(found[1].weapon == Weapon::Basketball);
    CHECK(nameOf(found[1]) == nullptr);
}

TEST(keepsToTheRoomForSpecialWeapons) {
    test::startWithoutHud();
    FakeVariants fake;
    fake.add(20, Weapon::KloseK17, "One");
    fake.add(30, Weapon::KloseK17, "Two");
    WeaponVariant room[1];
    CHECK_EQUAL(weaponVariants(room).size(), 1);
}

TEST(hasNoSpecialWeaponsWithoutTheTable) {
    test::startWithoutHud();
    WeaponVariant room[4];
    CHECK_EQUAL(weaponVariants(room).size(), 0);
}
