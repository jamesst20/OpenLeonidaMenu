#include "check.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

template <typename Info> bool isSorted(List<const Info> all) {
    for (int32_t i = 1; i < all.size(); i++) {
        if (all[i].kind < all[i - 1].kind) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST(hashesNamesLikeTheGame) {
    CHECK_EQUAL(hashOf("emerus"), 0x9132b1fa6b156c7c);
    CHECK_EQUAL(hashOf("Emerus"), 0x9132b1fa6b156c7c);
    CHECK_EQUAL(hashOf("grid_sml_l_veh_emerus"), 0xbb19b32e7e3ee2f5);
    CHECK_EQUAL(hashOf("weaponspec_pistol_service_default"), 0xa065cbb863a2a541);
    CHECK_EQUAL(hashOf("weapons"), 0xe7f899e554dff6a0);
    CHECK_EQUAL(textKeyOf("weaponspec_melee_crowbar_01a"), static_cast<uint32_t>(Weapon::Crowbar));
}

TEST(everyVehicleIsInAGroup) {
    int32_t total = 0;
    for (int32_t i = 0; i < vehicleKinds; i++) {
        const auto kind = static_cast<VehicleKind>(i);
        CHECK(vehiclesOf(kind).size() > 0);
        CHECK(nameOf(kind)[0] != '\0');
        total += vehiclesOf(kind).size();
    }
    CHECK_EQUAL(total, allVehicles().size());
    CHECK_EQUAL(total, 325);
    CHECK(isSorted(allVehicles()));
}

TEST(findsAVehicle) {
    const VehicleInfo *info = infoOf(VehicleModel::Buffalo07);
    CHECK(info != nullptr);
    CHECK_EQUAL(info->englishName, "'07 Buffalo");
    CHECK_EQUAL(info->picture.name, hashOf("grid_sml_l_veh_buffalo"));
    CHECK(infoOf(VehicleModel::None) == nullptr);

    for (const VehicleInfo &vehicle : allVehicles()) {
        CHECK(infoOf(vehicle.model) == &vehicle);
    }
}

TEST(everyWeaponIsInAGroup) {
    int32_t total = 0;
    for (int32_t i = 0; i < weaponKinds; i++) {
        const auto kind = static_cast<WeaponKind>(i);
        CHECK(weaponsOf(kind).size() > 0);
        CHECK(nameOf(kind)[0] != '\0');
        total += weaponsOf(kind).size();
    }
    CHECK_EQUAL(total, allWeapons().size());
    CHECK_EQUAL(total, 117);
    CHECK(isSorted(allWeapons()));
}

TEST(findsAWeapon) {
    const WeaponInfo *info = infoOf(Weapon::Crowbar);
    CHECK(info != nullptr);
    CHECK_EQUAL(info->englishName, "Crowbar");
    CHECK(info->kind == WeaponKind::Melee);
    CHECK(infoOf(Weapon::None) == nullptr);

    for (const WeaponInfo &weapon : allWeapons()) {
        CHECK(infoOf(weapon.weapon) == &weapon);
        CHECK(weapon.picture.name != 0);
    }
}

TEST(findsIconsByTheirName) {
    CHECK_EQUAL(icons::named("blip_store_paint"), icons::brush);
    CHECK_EQUAL(icons::named("blip_vehicle_engine"), icons::engine);
    CHECK_EQUAL(icons::named("blip_vehicle_battery"), icons::battery);
}
