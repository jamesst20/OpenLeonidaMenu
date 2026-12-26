#include "ol/inventory.hpp"

#include "core/item_catalog.hpp"
#include "core/objects.hpp"
#include "core/request.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr uint32_t itemAdded = 0xbc9403c8; /* the reason for a change */
constexpr uint32_t nothing = 0xa1212100;

/* What the game answers for somebody without a weapon. */
constexpr uint32_t bareHands = 0xa2719263;
constexpr uint32_t emptyHands = 0x5595784f;

struct NewItem {
    uint8_t unknown1[0x60];
    uint32_t variant; /* or else the weapon */
    Weapon weapon;
    uint8_t unknown2[0x8];
    uint32_t reason;
    int32_t amount;
    uint32_t unknown3;
    uint8_t unknown4[0xc];
};

static_assert(offsetof(NewItem, weapon) == 0x64, "items must match the game");
static_assert(offsetof(NewItem, reason) == 0x70, "items must match the game");
static_assert(sizeof(NewItem) == 0x88, "items must match the game");

using AddItem = void(uint32_t *request, void *contents, const NewItem *item, const void *options);
using GiveItem = void(uint32_t *request, InventoryData *to, ItemId item, int64_t amount, uint32_t reason,
                      const void *options);

/* Keeps the game from changing inventories in the meantime. */
class InventoryLock {
  public:
    InventoryLock() { addresses::lockEnter.function<Use>()(addresses::inventoryLock.get()); }
    ~InventoryLock() { addresses::lockLeave.function<Use>()(addresses::inventoryLock.get()); }

    InventoryLock(const InventoryLock &) = delete;
    InventoryLock &operator=(const InventoryLock &) = delete;

  private:
    using Use = void(uintptr_t lock);
};

bool addTo(InventoryData *all, const NewItem &added) {
    alignas(16) static NewItem item;
    alignas(16) static uint8_t options[0x70];
    static uint32_t request;
    if (!all || !areKnown(needs<Inventory::weaponNeeds>)) {
        return false;
    }
    __builtin_memset(options, 0, sizeof options);
    item = added;
    request = 0;
    {
        const InventoryLock lock;
        addresses::inventoryAdd.function<AddItem>()(&request, all->contents, &item, options);
    }
    return isAccepted(request);
}

} // namespace

InventoryData *Inventory::data() const {
    auto *const find = addresses::inventoryOf.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = owner_.object();
    if (!find || !object) {
        return nullptr;
    }
    const uintptr_t component = find(numberOf(object));
    return component ? reinterpret_cast<InventoryData *>(memory::readPointer(component + 0x18)) : nullptr;
}

bool Inventory::hasWeapon(Weapon weapon) const {
    return natives::pedHasWeapon.call<bool>(owner_, weapon, 0, 0);
}

Weapon Inventory::currentWeapon() const {
    static uint32_t weapon;
    weapon = bareHands;
    natives::pedCurrentWeapon.call(owner_, &weapon, 0, 0);
    return weapon == bareHands || weapon == emptyHands ? Weapon::None : static_cast<Weapon>(weapon);
}

bool Inventory::giveWeapon(Weapon weapon, int32_t amount) const {
    return addTo(data(), {.weapon = weapon, .reason = itemAdded, .amount = amount, .unknown3 = nothing});
}

bool Inventory::giveWeapon(const WeaponVariant &variant) const {
    return addTo(data(), {.variant = variant.id, .reason = itemAdded, .unknown3 = nothing});
}

void Inventory::equip(Weapon weapon) const {
    natives::pedCanSwitchWeapon.call(owner_, true);
    natives::pedEquipWeapon.call(owner_, weapon, true, 0, 0, true, 0);
}

Gun Inventory::gun(Weapon weapon) const {
    return Gun(owner_, weapon);
}

uint64_t modelOf(ItemId item) {
    return ItemCatalog().find(static_cast<uint32_t>(item)).model;
}

int32_t Inventory::amountOf(ItemId item) const {
    auto *const amount = addresses::inventoryAmount.function<int32_t(const void *contents, ItemId item)>();
    const InventoryData *all = data();
    return amount && all ? amount(all->contents, item) : 0;
}

bool Inventory::giveItem(ItemId item, int32_t amount) const {
    alignas(16) static uint32_t request[16];
    auto *const give = addresses::inventoryGive.function<GiveItem>();
    InventoryData *to = data();
    if (!give || !to) {
        return false;
    }
    __builtin_memset(request, 0, sizeof request);
    give(request, to, item, amount, itemAdded, nullptr);
    return isAccepted(request[0]);
}

} // namespace ol
