#include "ol/weapon_variant.hpp"

#include "core/asset_table.hpp"
#include "core/item_catalog.hpp"
#include "core/item_text.hpp"
#include "ol/game_text.hpp"

namespace ol {

namespace {

constexpr uint32_t mostSlots = 64; /* of one item */

/* What a weapon is made of. Most of these are what the gun shop sells, with every part listed. */
struct Assembly {
    Asset asset;
    uint8_t unknown[0x8];
    uintptr_t weapon; /* the asset of its item */
    uint32_t partCount;
    uint32_t partCapacity;
    uintptr_t parts; /* the assets of their items */
};

static_assert(offsetof(Assembly, weapon) == 0x28, "assemblies must match the game");
static_assert(offsetof(Assembly, parts) == 0x38, "assemblies must match the game");

struct Slot {
    uint32_t id;
    uint32_t unknown[2];
};

struct Place {
    uint32_t slot;
    uint32_t unknown;
};

uint32_t itemOf(uintptr_t asset) {
    return memory::read<uint32_t>(asset + offsetof(Asset, id));
}

bool hasSlot(const ItemType &type, uint32_t slot) {
    for (uint32_t i = 0; i < type.slotCount && i < mostSlots; i++) {
        if (memory::read<Slot>(type.slots + (i * sizeof(Slot))).id == slot) {
            return true;
        }
    }
    return false;
}

/* Whether an item goes right into a weapon, in the place of what holds the parts of an ordinary one. */
bool goesInto(const CatalogItem &weapon, const CatalogItem &item) {
    if (weapon.type == 0 || item.type == 0) {
        return false;
    }
    const auto weaponType = memory::read<ItemType>(weapon.type);
    const auto itemType = memory::read<ItemType>(item.type);
    for (uint32_t i = 0; i < itemType.placeCount && i < mostSlots; i++) {
        if (hasSlot(weaponType, memory::read<Place>(itemType.places + (i * sizeof(Place))).slot)) {
            return true;
        }
    }
    return false;
}

WeaponVariant read(uintptr_t address, const ItemCatalog &catalog) {
    const auto assembly = memory::read<Assembly>(address);
    if (assembly.asset.isLoaded != 1 || assembly.weapon == 0 || assembly.partCount == 0 || assembly.parts == 0) {
        return {};
    }
    const uint32_t weapon = itemOf(assembly.weapon);
    const uint32_t item = itemOf(memory::readPointer(assembly.parts));
    if (!goesInto(catalog.find(weapon), catalog.find(item))) {
        return {};
    }
    return {.id = assembly.asset.id, .weapon = static_cast<Weapon>(weapon), .item = item};
}

} // namespace

List<const WeaponVariant> weaponVariants(List<WeaponVariant> room) {
    if (!areKnown(needs<weaponVariantNeeds>)) {
        return {};
    }
    const AssetTable table(addresses::weaponVariants);
    const ItemCatalog catalog;
    int32_t used = 0;
    for (uint32_t i = 0; i < table.size() && used < room.size(); i++) {
        if (const WeaponVariant variant = read(table.at(i), catalog)) {
            room[used++] = variant;
        }
    }
    return {room.begin(), used};
}

const char *nameOf(const WeaponVariant &variant) {
    return gameText(itemTextKey(variant.item, ItemText::Name));
}

} // namespace ol
