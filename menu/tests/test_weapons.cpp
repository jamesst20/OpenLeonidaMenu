#include "core/inventory_abi.hpp"
#include "groups.hpp"
#include "rows.hpp"
#include "weapon/ammo_abi.hpp"
#include "weapon/carried.hpp"
#include "weapon/weapon.hpp"

#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_variants.hpp"
#include "recorded.hpp"

#include <algorithm>
#include <cstring>

/* The pages with vehicles and weapons, and how the player gets a weapon. */

using namespace ol;

namespace {

using Equip = test::Recorded<natives::pedEquipWeapon>;
using CurrentWeapon = test::Recorded<natives::pedCurrentWeapon>;

constexpr uint32_t carrier = 0xc0000003; /* the player */
constexpr uint32_t refused = 7;

/* A weapon in the inventory of the game. */
struct WeaponItem {
    uint8_t unknown1[0x20];
    uint32_t id[4];
    uint64_t unknown2;
    const void *info;
    uint64_t unknown3;
    const void *type;
    uint64_t unknown4;
    uint32_t carrier;
    uint32_t owner;
};

uint8_t weaponType;
uint32_t weaponInfos[2][4];
WeaponItem items[2];
const void *const itemList[] = {&items[0], &items[1]};

InventoryData bag;
const void *component[4] = {nullptr, nullptr, nullptr, &bag};
int32_t lock;

bool isFull;
Weapon owned;
Weapon added;
uint32_t addedVariant;
int32_t amount;
int32_t adds;
uint32_t removedId[4];
uint32_t storedId[4];

/* --- The game's functions --- */

void enterLock(uintptr_t which) {
    CHECK(which == reinterpret_cast<uintptr_t>(&lock));
    lock++;
}

void leaveLock(uintptr_t which) {
    CHECK(which == reinterpret_cast<uintptr_t>(&lock));
    lock--;
}

void addItem(uint32_t *request, void *contents, const detail::NewItem *item, const void * /*options*/) {
    CHECK(contents == bag.contents);
    CHECK_EQUAL(lock, 1);
    addedVariant = item->variant;
    added = item->weapon;
    amount = item->amount;
    adds++;
    *request = isFull ? refused : 1;
}

/* A weapon with an id that counts up from `id`. The owner is 0 for one that was only picked up. */
void carry(int32_t slot, Weapon weapon, uint32_t owner, uint32_t id) {
    weaponInfos[slot][2] = static_cast<uint32_t>(weapon);
    items[slot] = {
        .id = {id, id + 1, id + 2, id + 3},
        .info = weaponInfos[slot],
        .type = &weaponType,
        .carrier = carrier,
        .owner = owner,
    };
    bag.count = static_cast<uint32_t>(slot) + 1;
}

void startGiving(const char *settings = nullptr) {
    test::start(settings);
    Equip::use();
    CurrentWeapon::use();
    test::put(addresses::inventoryAdd, addItem);
    test::put(addresses::inventoryLock, &lock);
    test::put(addresses::lockEnter, enterLock);
    test::put(addresses::lockLeave, leaveLock);
    test::put(addresses::noRequest, &refused);
    test::put(addresses::inventoryOf, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(component); });
    test::put(menu::addresses::weaponItem, &weaponType);
    test::put(
        natives::pedHasWeapon, +[](NativeContext *context) {
            context->result[0].u = context->args[2].u == static_cast<uint32_t>(owned) ? 1 : 0;
        });
    test::put(
        menu::natives::pedRemoveItem,
        +[](NativeContext *context) { std::memcpy(removedId, context->args[2].p, sizeof removedId); });
    test::put(
        menu::natives::inventoryPutAway, +[](NativeContext *context) {
            CHECK_EQUAL(context->args[0].u, carrier);
            std::memcpy(storedId, context->args[1].p, sizeof storedId);
        });
    isFull = false;
    owned = Weapon::None;
    added = Weapon::None;
    addedVariant = 0;
    adds = 0;
    std::ranges::fill(removedId, 0U);
    std::ranges::fill(storedId, 0U);
    bag.owner = carrier;
    bag.count = 0;
    bag.items = reinterpret_cast<uintptr_t>(itemList);
}

void openGroup(WeaponKind kind) {
    startGiving();
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Get a weapon"));
    CHECK(rows::choose(labelOf(groupOf(kind)).c_str()));
}

bool isRefused() {
    return test::game.message.find("did not accept") != std::string::npos;
}

void checkGroups(List<const CatalogGroup> groups) {
    for (const CatalogGroup &group : groups) {
        CHECK(group.icon != 0);
        CHECK(group.entries.size() > 0);
        for (const CatalogEntry &entry : group.entries) {
            CHECK(entry.id != 0);
        }
    }
}

} // namespace

/* --- The pages ------------------------------------------------------------------------------- */

TEST(theListsAreComplete) {
    test::start();
    checkGroups(vehicleGroups());
    checkGroups(weaponGroups());
}

/* Every entry must be on its page, whatever the length of the group. */
TEST(theLastVehicleOfEachGroupCanBeReached) {
    test::start();
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("All vehicles"));
    for (const CatalogGroup &group : vehicleGroups()) {
        CHECK(rows::choose(labelOf(group).c_str()));
        CHECK(rows::select(group.entries[group.entries.size() - 1].name));
        test::press(buttons::circle);
    }
}

TEST(showsThePictureOfAWeapon) {
    openGroup(WeaponKind::Pistol);
    CHECK(rows::select("Duke 1922"));
    fake::loadedTextures.insert(infoOf(Weapon::Duke1922)->picture.name);
    test::frame();
    CHECK(!fake::drawTextureCalls.empty());
}

/* --- Ammo ------------------------------------------------------------------------------------ */

namespace {

constexpr uint32_t rifleAmmo = 0x1234;

/* A gun whose ammo behaves like that of the game: the rounds in the clip are part of the total. */
struct GunWithAmmo {
    alignas(8) uint8_t data[0x1194] = {};
    int32_t clip[5] = {};
    int32_t total = 0;

    GunWithAmmo(int32_t size, int32_t rounds, int32_t total) : total(total) {
        const int32_t *const clips = clip;
        constexpr uint16_t one = 1;
        std::memcpy(data + 0x328, &clips, sizeof clips);
        std::memcpy(data + 0x330, &one, sizeof one);
        std::memcpy(data + 0x1190, &size, sizeof size);
        clip[3] = rounds;
        gun = this;
        test::put(
            menu::addresses::heldGun, +[](uint32_t /*number*/) -> const menu::abi::HeldGun * {
                return gun ? reinterpret_cast<const menu::abi::HeldGun *>(gun->data) : nullptr;
            });
        test::put(
            addresses::inventoryAmount, +[](const void * /*contents*/, ItemId item) {
                CHECK_EQUAL(static_cast<uint32_t>(item), rifleAmmo);
                return gun->total;
            });
        test::put(
            natives::pedCurrentWeapon, +[](NativeContext *context) {
                constexpr Weapon held = Weapon::Duke556;
                std::memcpy(context->args[2].p, &held, sizeof held);
            });
        test::put(menu::natives::pedAmmoType, +[](NativeContext *context) { context->result[0].u = rifleAmmo; });
        test::put(
            menu::natives::pedMaxAmmo, +[](NativeContext *context) {
                constexpr int32_t most = 200;
                std::memcpy(context->args[2].p, &most, sizeof most);
            });
        test::put(
            menu::natives::pedSetAmmo, +[](NativeContext *context) {
                CHECK_EQUAL(context->args[2].u, rifleAmmo);
                gun->total = static_cast<int32_t>(context->args[3].u);
            });
        test::put(
            menu::natives::pedRefillClip, +[](NativeContext * /*context*/) {
                int32_t clipSize = 0;
                std::memcpy(&clipSize, gun->data + 0x1190, sizeof clipSize);
                gun->clip[3] = std::min(clipSize, gun->total);
            });
    }

    GunWithAmmo(const GunWithAmmo &) = delete;
    GunWithAmmo &operator=(const GunWithAmmo &) = delete;
    ~GunWithAmmo() { gun = nullptr; }

    [[nodiscard]] int32_t rounds() const { return clip[3]; }
    [[nodiscard]] int32_t reserve() const { return total - clip[3]; }

    static inline GunWithAmmo *gun;
};

void chooseAmmo(const char *label) {
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose(label));
    test::frames(15);
}

} // namespace

TEST(maxAmmoFillsTheClipAndTheReserve) {
    startGiving();
    const GunWithAmmo gun(30, 16, 16);
    chooseAmmo("Max ammo");
    CHECK_EQUAL(gun.rounds(), 30);
    CHECK_EQUAL(gun.reserve(), 200);
}

TEST(refillingTheClipKeepsTheReserve) {
    startGiving();
    const GunWithAmmo gun(30, 16, 16 + 90);
    chooseAmmo("Refill the magazine");
    CHECK_EQUAL(gun.rounds(), 30);
    CHECK_EQUAL(gun.reserve(), 90);

    CHECK(rows::choose("Refill the magazine"));
    test::frames(15);
    CHECK_EQUAL(gun.reserve(), 90);
}

TEST(anEmptyReserveStillFillsTheClip) {
    startGiving();
    const GunWithAmmo gun(200, 16, 16);
    chooseAmmo("Refill the magazine");
    CHECK_EQUAL(gun.rounds(), 200);
    CHECK_EQUAL(gun.reserve(), 0);
}

/* --- Giving a weapon ------------------------------------------------------------------------- */

TEST(givesAWeaponAndEquipsItWhenItArrives) {
    openGroup(WeaponKind::Pistol);
    CHECK(rows::choose("Duke 1922"));
    CHECK(added == Weapon::Duke1922);
    CHECK_EQUAL(lock, 0);
    test::frames(10);
    CHECK_EQUAL(Equip::count, 0);

    owned = added;
    test::frames(10);
    CHECK_EQUAL(Equip::count, 1);
    CHECK_EQUAL(Equip::args[2].u, static_cast<uint32_t>(Weapon::Duke1922));
    CHECK_EQUAL(adds, 1);
}

TEST(onlyEquipsAWeaponThatIsCarried) {
    openGroup(WeaponKind::Pistol);
    owned = Weapon::Duke1922;
    CHECK(rows::choose("Duke 1922"));
    test::frames(2);
    CHECK_EQUAL(adds, 0);
    CHECK_EQUAL(Equip::count, 1);
}

TEST(dropsAWeaponToBePickedUp) {
    using Drop = test::Recorded<menu::natives::pedDropWeapon>;
    openGroup(WeaponKind::Pistol);
    Drop::use();
    test::press(buttons::circle);
    CHECK(rows::choose("Put it on the ground"));
    CHECK(rows::choose(labelOf(groupOf(WeaponKind::Pistol)).c_str()));
    CHECK(rows::choose("Duke 1922"));
    owned = added;
    test::frames(40);
    CHECK_EQUAL(Equip::count, 1);
    CHECK_EQUAL(Drop::count, 0); /* it is not in the hands yet */

    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { std::memcpy(context->args[2].p, &owned, sizeof owned); });
    test::frames(30);
    CHECK_EQUAL(Drop::count, 1);
    CHECK_EQUAL(Drop::args[2].u, 1);
    owned = Weapon::None;
    test::frames(40);
    CHECK_EQUAL(Drop::count, 1);
    CHECK(test::game.message.find("on the ground") != std::string::npos);

    /* One that the player carries stays with them. */
    owned = Weapon::Duke1922;
    CHECK(rows::choose("Duke 1922"));
    test::frames(40);
    CHECK_EQUAL(Drop::count, 1);
    test::press(buttons::circle);
    CHECK(rows::choose("Put it on the ground"));
}

TEST(makesRoomWithAWeaponOfTheSameKind) {
    openGroup(WeaponKind::Pistol);
    carry(0, Weapon::KloseK17, 0, 20);
    carry(1, Weapon::Duke556, 0, 10);
    isFull = true;
    CHECK(rows::choose("Duke 1922"));
    CHECK_EQUAL(removedId[0], 21); /* the game wants the halves of the id swapped */
    CHECK_EQUAL(removedId[1], 20);
    CHECK_EQUAL(removedId[2], 23);
    CHECK_EQUAL(removedId[3], 22);
    CHECK_EQUAL(adds, 1);
    isFull = false;
    test::frames(15);
    CHECK_EQUAL(adds, 2);
    owned = added;
    test::frames(2);
    CHECK_EQUAL(Equip::count, 1);
}

TEST(aWeaponThatWasPickedUpGoesFirst) {
    openGroup(WeaponKind::Pistol);
    carry(0, Weapon::KloseK17, carrier, 20);
    carry(1, Weapon::KloseK17, 0, 30);
    isFull = true;
    CHECK(rows::choose("Duke 1922"));
    CHECK_EQUAL(removedId[0], 31);
    CHECK_EQUAL(storedId[0], 0);
}

TEST(putsAnOwnedWeaponInTheStorage) {
    openGroup(WeaponKind::Pistol);
    carry(0, Weapon::KloseK17, carrier, 20);
    isFull = true;
    CHECK(rows::choose("Duke 1922"));
    CHECK_EQUAL(removedId[0], 0);
    CHECK_EQUAL(storedId[0], 21);
    CHECK_EQUAL(storedId[1], 20);
    test::frames(25);
    CHECK_EQUAL(adds, 3); /* asks until there is room */
    isFull = false;
    test::frames(30);
    CHECK_EQUAL(adds, 4);
    CHECK(!isRefused());
}

TEST(storesTheOtherGuns) {
    startGiving();
    static int32_t stored;
    stored = 0;
    test::put(
        natives::pedCurrentWeapon, +[](NativeContext *context) {
            constexpr Weapon held = Weapon::KloseK17;
            std::memcpy(context->args[2].p, &held, sizeof held);
        });
    test::put(
        menu::natives::inventoryPutAway, +[](NativeContext *context) {
            std::memcpy(storedId, context->args[1].p, sizeof storedId);
            stored++;
        });
    carry(0, Weapon::KloseK17, carrier, 20);
    carry(1, Weapon::Duke556, carrier, 30);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Put my other guns in storage"));
    test::frames(60);
    CHECK_EQUAL(stored, 1);
    CHECK_EQUAL(storedId[0], 31);
    CHECK(test::game.message.find("storage") != std::string::npos);

    carry(1, Weapon::Duke556, 0, 30); /* not their own */
    CHECK(rows::choose("Put my other guns in storage"));
    test::frames(60);
    CHECK_EQUAL(stored, 1);
}

TEST(restoresTheLoadoutWithTheSameGunInTheHands) {
    startGiving();
    carry(0, Weapon::Molotov, 1, 20);
    carry(1, Weapon::Duke1922, 1, 30);
    test::put(
        natives::pedCurrentWeapon, +[](NativeContext *context) {
            constexpr Weapon held = Weapon::Duke1922;
            std::memcpy(context->args[2].p, &held, sizeof held);
        });
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Save loadout"));
    CHECK(rows::choose("Restore loadout"));
    test::frames(5);
    CHECK_EQUAL(adds, 1); /* no more of what is thrown */
    CHECK(added == Weapon::Duke1922);

    bag.count = 0;
    CHECK(rows::choose("Restore loadout"));
    CHECK(added == Weapon::Molotov);
    owned = Weapon::Molotov; /* it arrived */
    test::frames(5);
    CHECK_EQUAL(adds, 3);
    CHECK(added == Weapon::Duke1922);
}

/* A special weapon has the item that makes it special inside it. */
TEST(restoresASpecialWeaponAsWhatItWas) {
    constexpr uint32_t special = 0x500;
    startGiving();
    test::FakeVariants variants;
    variants.add(special, Weapon::KloseK17, "Klose K17 Night Hawk");
    static WeaponVariant room[4];
    const uint32_t look = weaponVariants(room)[0].item;
    static uint32_t lookInfo[4];
    static WeaponItem inside;
    static const void *children[1];
    lookInfo[2] = look;
    inside = {.info = lookInfo};
    children[0] = &inside;
    const auto carrySpecial = [] {
        carry(0, Weapon::KloseK17, 1, 20);
        const uint16_t count = 1;
        const void *const list = children;
        std::memcpy(&items[0].unknown1[0x8], &list, sizeof list);
        std::memcpy(&items[0].unknown1[0x10], &count, sizeof count);
    };
    carrySpecial();
    test::put(
        natives::pedCurrentWeapon, +[](NativeContext *context) {
            constexpr Weapon held = Weapon::KloseK17;
            std::memcpy(context->args[2].p, &held, sizeof held);
        });
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Save loadout"));
    CHECK_EQUAL(test::game.message, "Loadout saved, with your special weapons.");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("loadout_special=") != std::string::npos);
    test::openMenu();

    owned = Weapon::KloseK17; /* it is still there, as what it was: nothing to do */
    CHECK(rows::choose("Restore loadout"));
    test::frames(30);
    CHECK_EQUAL(addedVariant, 0);

    bag.count = 0; /* it is gone */
    owned = Weapon::None;
    adds = 0;
    CHECK(rows::choose("Restore loadout"));
    test::frames(300); /* the ordinary one does not arrive, and then the special one is asked for */
    CHECK_EQUAL(addedVariant, special);
}

/* Another gun goes only when the game has no room, and never one of the loadout. */
TEST(aGunOutsideTheLoadoutMakesRoomForIt) {
    startGiving();
    CHECK(roomOf(Weapon::Duke1922) == roomOf(Weapon::KloseK17));
    carry(0, Weapon::Duke1922, 1, 30);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Save loadout"));

    carry(0, Weapon::KloseK17, 1, 40);
    CHECK(rows::choose("Restore loadout"));
    CHECK(added == Weapon::Duke1922);
    CHECK_EQUAL(storedId[0], 0); /* there is room for both */

    isFull = true;
    CHECK(rows::choose("Restore loadout"));
    CHECK_EQUAL(storedId[0], 41);
}

TEST(aWeaponOfTheLoadoutDoesNotMakeRoomForAnother) {
    startGiving();
    carry(0, Weapon::Duke1922, 0, 30);
    carry(1, Weapon::KloseK17, 0, 40);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Save loadout"));

    bag.count = 1; /* the other one is gone, and the game takes no more */
    isFull = true;
    CHECK(rows::choose("Restore loadout"));
    test::frames(5);
    CHECK_EQUAL(removedId[0], 0);
    CHECK(isRefused());
}

TEST(restoresTheLoadoutAfterARestart) {
    startGiving();
    carry(0, Weapon::Duke1922, 1, 30);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Save loadout"));
    bag.count = 0;
    CHECK(rows::choose("Save loadout")); /* empty hands change nothing */
    CHECK_EQUAL(test::game.message, "You carry no weapon.");
    test::press(test::openCombo);
    const std::string saved = test::game.saved;

    startGiving(saved.c_str());
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Restore loadout"));
    CHECK_EQUAL(adds, 1);
    CHECK(added == Weapon::Duke1922);

    startGiving();
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("My guns"));
    CHECK(rows::choose("Restore loadout"));
    CHECK_EQUAL(test::game.message, "Save a loadout first.");
}

TEST(replacesTheMeleeWeapon) {
    openGroup(WeaponKind::Melee);
    carry(0, Weapon::CombatKnife, 0, 20);
    CHECK(rows::choose("Crowbar"));
    CHECK_EQUAL(removedId[0], 21);
    CHECK_EQUAL(adds, 0);
    test::frames(15);
    CHECK_EQUAL(adds, 1);
    CHECK(added == Weapon::Crowbar);
}

TEST(onlyThrownWeaponsHaveAnAmount) {
    openGroup(WeaponKind::Thrown);
    CHECK(rows::choose(infoOf(Weapon::Molotov)->englishName));
    CHECK_EQUAL(amount, 5);
    openGroup(WeaponKind::Melee);
    CHECK(rows::choose("Crowbar"));
    CHECK_EQUAL(amount, 0);
}

TEST(saysWhenTheGameRefusesAWeapon) {
    openGroup(WeaponKind::Pistol);
    isFull = true;
    CHECK(rows::choose("Duke 1922"));
    CHECK(isRefused());
}

TEST(saysWhenAWeaponDoesNotArrive) {
    openGroup(WeaponKind::Pistol);
    CHECK(rows::choose("Duke 1922"));
    test::frames(250);
    CHECK_EQUAL(Equip::count, 0);
    CHECK(isRefused());
}

/* --- Special weapons --------------------------------------------------------------------------- */

namespace {

constexpr uint32_t nightHawk = 0x500;

void openSpecialPistols(test::FakeVariants &variants) {
    variants.add(0x400, Weapon::Basketball, "");
    variants.add(nightHawk, Weapon::KloseK17, "Klose K17 Night Hawk");
    variants.add(0x600, Weapon::KloseK17, "Klose K17 Gold");
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Get a weapon"));
    CHECK(rows::choose("Special weapons"));
    CHECK(rows::choose("Pistols (2)"));
}

} // namespace

TEST(givesASpecialWeapon) {
    startGiving();
    test::FakeVariants variants;
    openSpecialPistols(variants);
    CHECK(rows::choose("Klose K17 Night Hawk"));
    CHECK_EQUAL(addedVariant, nightHawk);
    CHECK_EQUAL(adds, 1);

    owned = Weapon::KloseK17;
    test::frames(5);
    CHECK_EQUAL(Equip::count, 1);
    CHECK_EQUAL(Equip::args[2].u, static_cast<uint32_t>(Weapon::KloseK17));

    /* An ordinary weapon after it is ordinary again. */
    owned = Weapon::None;
    giveWeapons({&infoOf(Weapon::Duke1922)->weapon, 1});
    test::frames(2);
    CHECK_EQUAL(addedVariant, 0);
    CHECK(added == Weapon::Duke1922);
}

TEST(givesAVisibleMorgan) {
    constexpr uint32_t fromShop = 0x700;
    startGiving();
    test::FakeVariants variants;
    variants.addOrdinary(fromShop, Weapon::HawkAndLittleMorgan);
    variants.addOrdinary(0x800, Weapon::Duke1922);
    test::openMenu();
    giveWeapons({&infoOf(Weapon::HawkAndLittleMorgan)->weapon, 1});
    test::frames(2);
    CHECK_EQUAL(addedVariant, fromShop);
    owned = Weapon::HawkAndLittleMorgan;
    test::frames(2);
    CHECK_EQUAL(Equip::count, 1);

    owned = Weapon::None;
    giveWeapons({&infoOf(Weapon::Duke1922)->weapon, 1});
    test::frames(2);
    CHECK_EQUAL(addedVariant, 0);
}

TEST(aSpecialWeaponReplacesTheOrdinaryOne) {
    startGiving();
    test::FakeVariants variants;
    openSpecialPistols(variants);
    carry(0, Weapon::KloseK17, carrier, 20);
    owned = Weapon::KloseK17;
    CHECK(rows::choose("Klose K17 Night Hawk"));
    CHECK_EQUAL(storedId[0], 21);
    test::frames(5);
    CHECK_EQUAL(adds, 0);
    CHECK_EQUAL(Equip::count, 0);

    owned = Weapon::None;
    test::frames(15);
    CHECK_EQUAL(adds, 1);
    CHECK_EQUAL(addedVariant, nightHawk);
}

TEST(saysWhenTheOrdinaryWeaponStays) {
    startGiving();
    test::FakeVariants variants;
    openSpecialPistols(variants);
    owned = Weapon::KloseK17;
    CHECK(rows::choose("Klose K17 Night Hawk"));
    CHECK(isRefused());
    CHECK_EQUAL(adds, 0);
}

TEST(numbersSpecialWeaponsWithoutAName) {
    startGiving();
    test::FakeVariants variants;
    openSpecialPistols(variants);
    test::press(buttons::circle);
    CHECK(rows::choose("Sports (1)"));
    CHECK(rows::select("Basketball 1"));
}
