#include "weapon/carried.hpp"

using namespace ol;

namespace {

struct InventoryItem {
    uint8_t unknown1[0x8];
    uintptr_t children; /* the items inside it, as addresses */
    uint16_t childCount;
    uint8_t unknown5[0xe];
    uint32_t id[4];
    uint8_t unknown2[0x8];
    uintptr_t info;
    uint8_t unknown3[0x8];
    uintptr_t type;
    uint8_t unknown4[0x8];
    uint32_t carrier;
    uint32_t owner; /* 0 for a weapon that was only added for now */
};

static_assert(offsetof(InventoryItem, info) == 0x38, "items must match the game");
static_assert(offsetof(InventoryItem, carrier) == 0x58, "items must match the game");

} // namespace

Room roomOf(Weapon weapon) {
    const WeaponInfo *info = infoOf(weapon);
    if (!info || weapon == Weapon::FishingRod) {
        return Room::None;
    }
    switch (info->kind) {
    case WeaponKind::Tool:
        return Room::None;
    case WeaponKind::Thrown:
        return Room::Thrown;
    case WeaponKind::Melee:
    case WeaponKind::Sports:
        return Room::Melee;
    case WeaponKind::Pistol:
    case WeaponKind::Revolver:
        return Room::SmallGun;
    case WeaponKind::SubmachineGun: {
        const bool isSmall =
            weapon == Weapon::DeeverTechDSG || weapon == Weapon::WorthamW10 || weapon == Weapon::ZhangWuType9;
        return isSmall ? Room::SmallGun : Room::LargeGun;
    }
    default:
        return Room::LargeGun;
    }
}

bool isGun(Weapon weapon) {
    const Room room = roomOf(weapon);
    return room == Room::SmallGun || room == Room::LargeGun;
}

bool CarriedWeapon::putAway() const {
    constexpr uint32_t removed = 0x3b8f078a; /* the reason for a change */
    static uint32_t id[4];
    InventoryItem data = {};
    if (!memory::readBytes(item, &data, sizeof data)) {
        return false;
    }
    for (uint32_t i = 0; i < 4; i++) {
        id[i] = data.id[i ^ 1U];
    }
    if (isOwned) {
        menu::natives::inventoryPutAway.call(data.carrier, id);
    } else {
        menu::natives::pedRemoveItem.call(owner, id, removed);
    }
    return true;
}

CarriedWeapons carriedWeapons(const Person &owner) {
    constexpr uint32_t mostItems = 1024;
    CarriedWeapons carried;
    const InventoryData *all = owner.inventory().data();
    for (uint32_t i = 0; all && i < all->count && i < mostItems; i++) {
        InventoryItem data = {};
        const uintptr_t item = memory::readPointer(all->items + (i * sizeof(uintptr_t)));
        if (!memory::readBytes(item, &data, sizeof data) || data.type != menu::addresses::weaponItem.get() ||
            data.carrier != all->owner) {
            continue;
        }
        const auto weapon = memory::read<Weapon>(data.info + 8);
        if (roomOf(weapon) != Room::None) {
            carried.add({.owner = owner, .item = item, .weapon = weapon, .isOwned = data.owner != 0});
        }
    }
    return carried;
}

WeaponVariant variantOf(const CarriedWeapon &carried, List<const WeaponVariant> variants) {
    constexpr uint32_t mostInside = 16;
    InventoryItem data = {};
    if (!memory::readBytes(carried.item, &data, sizeof data)) {
        return {};
    }
    for (uint32_t i = 0; i < data.childCount && i < mostInside; i++) {
        InventoryItem child = {};
        if (!memory::readBytes(memory::readPointer(data.children + (i * sizeof(uintptr_t))), &child, sizeof child)) {
            continue;
        }
        const auto inside = memory::read<uint32_t>(child.info + 8);
        for (const WeaponVariant &variant : variants) {
            if (variant.weapon == carried.weapon && variant.item == inside) {
                return variant;
            }
        }
    }
    return {};
}

Loadout playerLoadout() {
    Loadout loadout;
    const Weapon held = Player::current().inventory().currentWeapon();
    for (const CarriedWeapon &carried : carriedWeapons()) {
        if (carried.weapon != held) {
            loadout.add(carried.weapon);
        }
    }
    if (roomOf(held) != Room::None) {
        loadout.add(held);
    }
    return loadout;
}
