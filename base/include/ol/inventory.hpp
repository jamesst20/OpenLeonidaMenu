#pragma once

#include "ol/entity.hpp"
#include "ol/weapon.hpp"
#include "ol/weapon_part.hpp"
#include "ol/weapon_variant.hpp"

/* Weapons and items that somebody carries. */

namespace ol {

/* The hash of something that is not a weapon. */
enum class ItemId : uint32_t { None = 0, Parachute = 0x2874ce7 };

/* What it looks like as an object in the world, or 0 when it has no model. Needs addresses::itemCatalog. */
uint64_t modelOf(ItemId item);

/* What the game keeps about it. */
struct InventoryData;

/* Get one with person.inventory(). */
class Inventory {
  public:
    explicit constexpr Inventory(const Entity &owner) : owner_(owner) {}

    [[nodiscard]] bool hasWeapon(Weapon weapon) const;

    /* What is in their hands. */
    [[nodiscard]] Weapon currentWeapon() const;

    /* Adds a weapon, which arrives some frames later. `amount` is for what is thrown. Returns false when the game
     * refuses it, as when there is no room. */
    bool giveWeapon(Weapon weapon, int32_t amount = 0) const;

    /* The same for a special one. The game keeps only one of each weapon, so they must not have an ordinary one. */
    bool giveWeapon(const WeaponVariant &variant) const;

    /* Takes a weapon that they have in the hands. */
    void equip(Weapon weapon) const;

    /* One of their guns, to change its parts. */
    [[nodiscard]] Gun gun(Weapon weapon) const;

    [[nodiscard]] int32_t amountOf(ItemId item) const;

    /* Returns false when the game refuses it, as when there is no room. */
    bool giveItem(ItemId item, int32_t amount = 1) const;

    /* nullptr when they have none. */
    [[nodiscard]] InventoryData *data() const;

    static constexpr auto weaponNeeds =
        listOf<natives::pedHasWeapon, natives::pedCurrentWeapon, natives::pedEquipWeapon, addresses::inventoryAdd,
               addresses::inventoryOf, addresses::inventoryLock, addresses::lockEnter, addresses::lockLeave,
               addresses::noRequest, addresses::entityObject>;
    static constexpr auto itemNeeds = listOf<addresses::inventoryGive, addresses::inventoryAmount,
                                             addresses::inventoryOf, addresses::noRequest, addresses::entityObject>;

  private:
    Entity owner_;
};

struct InventoryData {
    uint64_t unknown1;
    uint32_t owner; /* scripts use it as the id of the inventory */
    uint8_t unknown2[0x184];
    uint8_t contents[0x224];
    uint32_t count;
    uintptr_t items;
};

static_assert(offsetof(InventoryData, contents) == 0x190, "inventories must match the game");
static_assert(offsetof(InventoryData, items) == 0x3b8, "inventories must match the game");

} // namespace ol
