#include <iterator>

#include "check.hpp"
#include "fake_gun.hpp"

/* The parts of guns, and how they are changed. */

using namespace ol;
using test::FakeGun;

namespace {

constexpr WeaponSlot rail{0x10};
constexpr WeaponSlot thread{0x20};
constexpr WeaponSlot skin{0x30};

enum PartId : uint32_t { Sight = 10, Scope = 20, Brake = 30, Stripes = 40, Odd = 50, Skin = 60 };

/* A gun with two optics, a muzzle, a camo and a look of its own. */
class Shop {
  public:
    Shop() {
        gun.sell(Sight, rail, FakeGun::attachment, {FakeGun::optional, FakeGun::optic});
        gun.sell(Scope, rail, FakeGun::attachment, {FakeGun::optic});
        gun.sell(Brake, thread, FakeGun::attachment, {1, FakeGun::muzzle});
        gun.sell(Stripes, WeaponSlot::Camo, FakeGun::look);
        gun.sell(Odd, rail, FakeGun::unusual);
        gun.sell(Skin, skin, FakeGun::look);
    }

    FakeGun gun{Weapon::KloseK17};
};

Gun gunOf(Weapon weapon) {
    return Player::current().inventory().gun(weapon);
}

std::vector<uint32_t> idsOf(List<const WeaponPart> parts) {
    std::vector<uint32_t> ids;
    std::ranges::transform(parts, std::back_inserter(ids), &WeaponPart::id);
    return ids;
}

} // namespace

TEST(knowsWhatFitsAGun) {
    test::start();
    const Shop shop;
    const Gun gun = gunOf(Weapon::KloseK17);
    CHECK(static_cast<bool>(gun));

    WeaponPart room[mostGunParts];
    const List<WeaponPart> parts = gun.fittingParts(room);
    CHECK(idsOf(parts) == std::vector<uint32_t>({Sight, Scope, Brake, Stripes, Skin}));
    if (parts.size() != 5) {
        return;
    }
    CHECK(parts[0].kind == WeaponPartKind::Optic);
    CHECK(parts[0].slot == rail);
    CHECK(parts[0].isOptional);
    CHECK(!parts[1].isOptional);
    CHECK(parts[2].kind == WeaponPartKind::Muzzle);
    CHECK(parts[3].kind == WeaponPartKind::Look);
    CHECK(parts[4].kind == WeaponPartKind::Signature);

    WeaponPart small[2];
    CHECK_EQUAL(gun.fittingParts(small).size(), 2);
}

TEST(changesThePartsOfAGun) {
    test::start();
    Shop shop;
    const Gun gun = gunOf(Weapon::KloseK17);
    shop.gun.wear({Sight});
    CHECK_EQUAL(gun.partIn(rail).id, Sight);
    CHECK(!gun.partIn(thread));

    WeaponPart room[mostGunParts];
    const List<WeaponPart> all = gun.fittingParts(room);
    CHECK(gun.fit(all[1]));
    CHECK(shop.gun.worn() == std::vector<uint32_t>({Scope}));

    /* Several at once, one of which is there already. */
    CHECK(gun.fit({&all[1], 3}));
    CHECK(shop.gun.worn() == std::vector<uint32_t>({Scope, Brake, Stripes}));
    CHECK_EQUAL(shop.gun.commits, 2);

    const WeaponSlot slots[] = {thread, WeaponSlot::Camo, skin};
    CHECK(gun.takeOff(slots));
    CHECK(shop.gun.worn() == std::vector<uint32_t>({Scope}));

    WeaponPart worn[mostPartsOnGun];
    CHECK(idsOf(gun.parts(worn)) == std::vector<uint32_t>({Scope}));
}

TEST(usesNewParts) {
    test::start();
    Shop shop;
    shop.gun.wear({Sight});
    const Gun gun = gunOf(Weapon::KloseK17);
    CHECK(!gun.useParts());

    CHECK(gun.fit(WeaponPart{.id = Scope, .slot = rail}));
    CHECK(shop.gun.used().empty());
    CHECK(gun.useParts());
    CHECK(shop.gun.used() == std::vector<uint32_t>({Scope}));
    CHECK(!gun.useParts());
    CHECK(!gunOf(Weapon::Crowbar).useParts());
}

TEST(saysWhenAGunCannotBeChanged) {
    test::start();
    Shop shop;
    shop.gun.wear({Sight});
    const Gun gun = gunOf(Weapon::KloseK17);
    CHECK(gun.takeOff(thread)); /* nothing to do */

    shop.gun.refuse();
    CHECK(!gun.takeOff(rail));
    CHECK(shop.gun.worn() == std::vector<uint32_t>({Sight}));

    const Gun other = gunOf(Weapon::Crowbar);
    WeaponPart room[4];
    CHECK(!other);
    CHECK(!other.fit(WeaponPart{.id = Sight, .slot = rail}));
    CHECK(!other.takeOff(rail));
    CHECK_EQUAL(other.fittingParts(room).size(), 0);
    CHECK_EQUAL(other.parts(room).size(), 0);
}
