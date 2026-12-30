#include "check.hpp"
#include "fake_armory.hpp"
#include "fake_gun.hpp"
#include "fake_magazines.hpp"
#include "fake_pictures.hpp"
#include "groups.hpp"
#include "rows.hpp"
#include "weapon/gun_power.hpp"

#include "core/preview.hpp"
#include "ol/ol.hpp"

#include <string>

/* The bars beside a list of weapons, with a few guns that have easy numbers. */

using namespace ol;

namespace {

enum PartId : uint32_t { Sight = 10, Short = 20, Long = 30 };

constexpr FakeArmory::Step pistolLoss[] = {{.from = 30.0F, .left = 0.75F}, {.from = 50.0F, .left = 0.4F}};

FakeArmory::Gun pistol() {
    return {.damage = 25.0F, .loss = {std::begin(pistolLoss), std::end(pistolLoss)}, .parts = {Sight, Short, Long}};
}

bool isNear(float value, float wanted) {
    return __builtin_fabsf(value - wanted) < 0.002F;
}

/* On the page with all groups. */
void selectWeapon(Weapon weapon) {
    const WeaponInfo &info = *infoOf(weapon);
    CHECK(test::choose(labelOf(groupOf(info.kind)).c_str()));
    CHECK(test::select(nameOf(info)));
}

void openWeapons() {
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Get a weapon"));
}

std::string captionShown() {
    return pictureFacts().caption;
}

} // namespace

TEST(knowsHowGoodAGunIs) {
    test::start();
    FakeArmory armory;
    armory.add(Weapon::KloseK17, pistol());
    const GunPower power = GunPower::of(Weapon::KloseK17);
    CHECK(isNear(power.damage, 25.0F));
    CHECK(isNear(power.range, (30.0F + (20.0F * 0.75F) + (200.0F * 0.4F)) / 300.0F)); /* none beyond 250 m */
    CHECK(isNear(power.stability, 1.0F / 0.4F / 6.0F));
    CHECK(isNear(power.weight, 1.0F));
    CHECK(!GunPower::of(Weapon::Duke556));

    armory.add(Weapon::ShrewsburySM69, {.damage = 70.0F, .reach = 2000.0F, .shake = 0.1F});
    const GunPower sniper = GunPower::of(Weapon::ShrewsburySM69);
    CHECK(isNear(sniper.range, 1.0F));
    CHECK(isNear(sniper.stability, 1.0F));
}

TEST(aShortShotgunHitsHarderButNotAsFar) {
    test::start();
    FakeArmory armory;
    armory.add(Weapon::ShrewsburyHobo, {.damage = 30.0F,
                                        .pellets = 10,
                                        .loss = {{.from = 10.0F, .left = 0.5F}},
                                        .reach = 80.0F,
                                        .damageFactor = 1.1F,
                                        .rangeFactor = 0.5F});
    const GunPower power = GunPower::of(Weapon::ShrewsburyHobo);
    CHECK(isNear(power.damage, 165.0F)); /* with half of the pellets */
    CHECK(isNear(power.range, (5.0F + (75.0F * 0.5F)) / 300.0F));
}

TEST(morePowerUpCloseIsNoRange) {
    test::start();
    FakeArmory armory;
    armory.add(Weapon::FairviewKalinga50, {.damage = 60.0F, .loss = {{.from = 3.0F, .left = 1.75F}}});
    CHECK(isNear(GunPower::of(Weapon::FairviewKalinga50).range, 250.0F / 300.0F));
}

TEST(knowsTheUsualMagazine) {
    test::start();
    const test::FakeMagazines magazines({{.id = Sight}, {.id = Short, .rounds = 17}, {.id = Long, .rounds = 33}});
    FakeArmory armory;
    armory.add(Weapon::KloseK17, pistol());
    armory.add(Weapon::MasonAndKeenLongshot, {.damage = 30.0F, .fixedRounds = 2, .parts = {Long}});
    armory.add(Weapon::Machete, {.shot = 2, .damage = 150.0F, .parts = {Sight}});
    CHECK_EQUAL(roundsOf(Weapon::KloseK17), 17);
    CHECK_EQUAL(roundsOf(Weapon::MasonAndKeenLongshot), 2);
    CHECK_EQUAL(roundsOf(Weapon::Machete), 0);
    CHECK_EQUAL(roundsOf(Weapon::Duke556), 0);
}

TEST(theListOfWeaponsShowsHowGoodTheyAre) {
    test::start();
    const test::FakeMagazines magazines({{.id = Short, .rounds = 17}});
    FakeArmory armory;
    armory.add(Weapon::KloseK17, pistol());
    armory.add(Weapon::ArrasFlasher, {.shot = 8, .damage = 1.0F, .fixedRounds = 1});
    armory.add(Weapon::Machete, {.shot = 2, .damage = 150.0F});
    armory.add(Weapon::GasCan, {.shot = 1, .fixedRounds = 1000});
    openWeapons();

    selectWeapon(Weapon::KloseK17);
    CHECK(isPreviewVisible());
    CHECK(test::shows(">Damage<"));
    CHECK(test::shows(">25<"));
    CHECK(test::shows(">Range<"));
    CHECK(test::shows(">Stability<"));
    CHECK(test::shows(">Weight<"));
    CHECK_EQUAL(pictureFacts().barCount, 4);
    CHECK_EQUAL(captionShown(), "Pistol, 17 rounds");

    test::press(buttons::circle);
    selectWeapon(Weapon::ArrasFlasher); /* it shoots no bullets */
    CHECK_EQUAL(pictureFacts().barCount, 0);
    CHECK_EQUAL(captionShown(), "Pistol, 1 round");

    test::press(buttons::circle);
    selectWeapon(Weapon::Machete);
    CHECK_EQUAL(pictureFacts().barCount, 0);
    CHECK_EQUAL(captionShown(), "Melee weapon");

    test::press(buttons::circle);
    selectWeapon(Weapon::GasCan);
    CHECK_EQUAL(captionShown(), "Tool");
}

TEST(theEditorShowsTheFittedMagazine) {
    constexpr uint32_t magazine = 0x79ff1c54;
    constexpr WeaponSlot well{0x30};
    test::start();
    const test::FakeMagazines magazines({{.id = Short, .rounds = 17}, {.id = Long, .rounds = 33}});
    FakeArmory armory;
    armory.add(Weapon::KloseK17, pistol());
    test::FakeGun gun(Weapon::KloseK17);
    gun.sell(Short, well, test::FakeGun::attachment, {magazine});
    gun.sell(Long, well, test::FakeGun::attachment, {magazine});
    gun.wear({Long});
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { *static_cast<Weapon *>(context->args[2].p) = Weapon::KloseK17; });
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Customize a gun"));
    CHECK(isPreviewVisible());
    CHECK_EQUAL(pictureFacts().barCount, 4);
    CHECK_EQUAL(captionShown(), "Pistol, 33 rounds");
}
