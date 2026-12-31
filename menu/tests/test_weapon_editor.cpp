#include "check.hpp"
#include "fake_gun.hpp"
#include "rows.hpp"

#include "weapon/carried.hpp"

/* The Weapon Editor, with a gun that has a few parts. */

using namespace ol;
using test::FakeGun;

namespace {

constexpr WeaponSlot rail{0x10};
constexpr WeaponSlot thread{0x20};
constexpr WeaponSlot well{0x30};
constexpr WeaponSlot frame{0x40};
constexpr WeaponSlot skin{0x50};

constexpr uint32_t magazine = 0x79ff1c54;
constexpr uint32_t gold = 0x10ada8f2;
constexpr uint32_t fullLayout = 0x290d3a59;

enum PartId : uint32_t {
    Sight = 10,
    Scope = 20,
    Brake = 30,
    Short = 40,
    Long = 50,
    OnlyFrame = 60,
    Stripes = 70,
    Dots = 80,
    Skin = 90,
};

Weapon held;

/* The game answers through a pointer. */
void currentWeapon(NativeContext *context) {
    *static_cast<Weapon *>(context->args[2].p) = held;
}

class Range {
  public:
    explicit Range(Weapon weapon = Weapon::KloseK17) : gun(weapon) {
        gun.sell(Sight, rail, FakeGun::attachment, {FakeGun::optional, FakeGun::optic});
        gun.sell(Scope, rail, FakeGun::attachment, {FakeGun::optional, FakeGun::optic});
        gun.sell(Brake, thread, FakeGun::attachment, {FakeGun::optional, FakeGun::muzzle});
        gun.sell(Short, well, FakeGun::attachment, {magazine});
        gun.sell(Long, well, FakeGun::attachment, {magazine});
        gun.sell(Stripes, WeaponSlot::Camo, FakeGun::look);
        gun.sell(Dots, WeaponSlot::Camo, FakeGun::look);
        gun.sell(fullLayout, WeaponSlot::CamoLayout, FakeGun::look);
        gun.sell(gold, WeaponSlot::PrimaryMetalFinish, FakeGun::look);
        gun.sell(Skin, skin, FakeGun::look);
        gun.wear({Short});
        held = weapon;
        test::put(natives::pedCurrentWeapon, currentWeapon);
    }

    FakeGun gun;
};

void openEditor() {
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("Customize a gun");
}

/* The menu waits a little between changes. */
void waitForChange() {
    test::frames(12);
}

} // namespace

/* A gun that comes back with the loadout has what was on it. */
TEST(aLoadoutBringsBackWhatWasOnAGun) {
    test::start();
    Range range;
    range.gun.wear({Sight, Short});
    test::putRest(needs<Inventory::weaponNeeds, carriedNeeds, natives::pedCurrentWeapon>);
    static bool hasGun;
    hasGun = false;
    test::put(natives::pedHasWeapon, +[](NativeContext *context) { context->result[0].u = hasGun ? 1 : 0; });
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("My guns");
    CHECK(rows::choose("Save loadout"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("loadout_parts=") != std::string::npos);
    test::openMenu();

    range.gun.wear({Short});
    CHECK(rows::choose("Restore loadout"));
    hasGun = true;
    test::frames(400);
    CHECK(range.gun.worn() == std::vector<uint32_t>({Sight, Short}));
    CHECK(range.gun.used() == std::vector<uint32_t>({Sight, Short}));
}

TEST(aLoadoutSavesOnlyThePartThatCountsInASlot) {
    test::start();
    Range range;
    range.gun.wear({Scope, Sight, Short}); /* the first two are in the same slot */
    test::putRest(needs<Inventory::weaponNeeds, carriedNeeds, natives::pedCurrentWeapon>);
    static bool hasGun;
    hasGun = false;
    test::put(natives::pedHasWeapon, +[](NativeContext *context) { context->result[0].u = hasGun ? 1 : 0; });
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("My guns");
    CHECK(rows::choose("Save loadout"));

    range.gun.wear({Short});
    CHECK(rows::choose("Restore loadout"));
    hasGun = true;
    test::frames(400);
    CHECK(range.gun.worn() == std::vector<uint32_t>({Scope, Short}));
}

/* The player may have changed it since. */
TEST(aLoadoutLeavesAGunAloneThatIsStillThere) {
    test::start();
    Range range;
    range.gun.wear({Sight, Short});
    test::putRest(needs<Inventory::weaponNeeds, carriedNeeds, natives::pedCurrentWeapon>);
    test::put(natives::pedHasWeapon, +[](NativeContext *context) { context->result[0].u = 1; });
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("My guns");
    CHECK(rows::choose("Save loadout"));

    range.gun.wear({Short});
    CHECK(rows::choose("Restore loadout"));
    test::frames(400);
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short}));
}

/* When the game does not give the gun back, the one in the storage is left alone. */
TEST(aLoadoutDoesNotChangeAGunInTheStorage) {
    test::start();
    Range range;
    range.gun.wear({Sight, Short});
    test::putRest(needs<Inventory::weaponNeeds, carriedNeeds, natives::pedCurrentWeapon>);
    test::openMenu();
    rows::choose("Weapons");
    rows::choose("My guns");
    CHECK(rows::choose("Save loadout"));

    range.gun.wear({Short});
    CHECK(rows::choose("Restore loadout"));
    test::frames(400);
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short}));
}

TEST(asksForAGunToEdit) {
    test::start();
    const Range range;
    held = Weapon::Crowbar;
    openEditor();
    CHECK(test::shows("Hold a gun to change it"));
    test::press(buttons::circle);

    held = Weapon::KloseK17;
    rows::choose("Customize a gun");
    CHECK(test::shows("Klose K17"));
    CHECK(test::shows("Attachments"));
}

TEST(changesAttachmentsInPlace) {
    test::start();
    const Range range;
    openEditor();
    rows::choose("Attachments");
    CHECK(test::shows("Optic"));
    CHECK(test::shows("Muzzle"));
    CHECK(test::shows("Type 1"));

    rows::select("Optic");
    test::press(buttons::padRight);
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Sight, Short}));

    /* The first press counts at once, and the quick ones after it together. */
    for (int32_t i = 0; i < 4; i++) {
        test::press(buttons::padRight);
    }
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Scope, Short}));
    CHECK_EQUAL(range.gun.commits, 3);
}

TEST(showsPartsOfAnUnknownKind) {
    test::start();
    Range range(Weapon::GirardiES9);
    range.gun.sell(OnlyFrame, frame, FakeGun::attachment);
    range.gun.wear({Short, OnlyFrame});
    openEditor();
    rows::choose("Attachments");
    CHECK(test::shows("Other part"));
    rows::select("Other part");
    test::press(buttons::padLeft);
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short}));
}

TEST(changesTheLookOfAGun) {
    test::start();
    const Range range;
    openEditor();
    CHECK(test::shows(">None<"));
    CHECK(!test::shows(">Type 2<"));
    rows::choose("Camo");
    rows::choose("Type 2");
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short, Dots}));
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(">Type 2<"));

    rows::select("Camo layout");
    test::press(buttons::padRight);
    waitForChange();
    CHECK(test::shows("Full"));
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short, Dots, fullLayout}));

    rows::choose("Reset look");
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short}));

    rows::choose("Gold plating");
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short, gold}));
    CHECK(range.gun.used() == range.gun.worn());
}

TEST(equipsAGunWithEverything) {
    test::start();
    const Range range;
    openEditor();
    rows::choose("Fully equip");
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Sight, Brake, Long}));
}

TEST(keepsLooksOutOfTheAttachments) {
    test::start();
    Range range(Weapon::Duke1922);
    range.gun.sell(OnlyFrame, skin, FakeGun::attachment);
    openEditor();
    CHECK(test::shows("Signature"));
    rows::choose("Fully equip");
    waitForChange();
    CHECK(range.gun.worn() == std::vector<uint32_t>({Sight, Brake, Long}));
}

TEST(saysWhenTheGameRefusesAPart) {
    test::start();
    Range range;
    openEditor();
    range.gun.refuse();
    rows::choose("Gold plating");
    waitForChange();
    CHECK_EQUAL(test::game.message, "The game did not accept this change.");
    CHECK(range.gun.worn() == std::vector<uint32_t>({Short}));
}
