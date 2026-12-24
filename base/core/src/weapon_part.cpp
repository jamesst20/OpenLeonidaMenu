#include "ol/weapon_part.hpp"

#include "core/item_catalog.hpp"
#include "core/item_text.hpp"
#include "core/request.hpp"
#include "ol/game_text.hpp"
#include "ol/inventory.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr uint32_t mostItems = 1024;  /* of one person */
constexpr uint32_t mostChildren = 64; /* of one item */
constexpr uint32_t mostSlots = 64;    /* of one gun */

/* --- The items somebody has ------------------------------------------------------------------- */

/* An item in an inventory. A gun has one inside it that stands for all of its parts, and that has the parts inside. */
struct OwnedItem {
    uint8_t unknown1[0x8];
    uintptr_t children;
    uint16_t childCount;
    uint8_t unknown2[0xe];
    uint64_t id[2];
    uint8_t unknown3[0x8];
    uintptr_t info;
    WeaponSlot slot;
    uint32_t state;
};

static_assert(offsetof(OwnedItem, id) == 0x20, "items must match the game");
static_assert(offsetof(OwnedItem, info) == 0x38, "items must match the game");

constexpr uint32_t inUse = 1; /* in the state of an item */

/* The item that it is one of. */
uint32_t itemOf(const OwnedItem &owned) {
    return memory::read<uint32_t>(owned.info + 0x8);
}

/* Calls `visit` for each item in a list until it returns true. Returns whether it did. */
template <typename Visit> bool visitItems(uintptr_t items, uint32_t count, uint32_t most, Visit visit) {
    for (uint32_t i = 0; items != 0 && i < count && i < most; i++) {
        const uintptr_t address = memory::readPointer(items + (i * sizeof(uintptr_t)));
        if (address != 0 && visit(memory::read<OwnedItem>(address))) {
            return true;
        }
    }
    return false;
}

template <typename Visit> bool visitChildren(const OwnedItem &of, Visit visit) {
    return visitItems(of.children, of.childCount, mostChildren, visit);
}

/* --- Parts -------------------------------------------------------------------------------------- */

struct KindTag {
    uint32_t tag;
    WeaponPartKind kind;
};

/* What the game marks attachments with. Some have several of these, and the first one counts. */
constexpr KindTag kindTags[] = {
    {.tag = 0xd8fb41ab, .kind = WeaponPartKind::Optic},     {.tag = 0x526db5aa, .kind = WeaponPartKind::Sights},
    {.tag = 0x862fea23, .kind = WeaponPartKind::Muzzle},    {.tag = 0xa2f2410c, .kind = WeaponPartKind::Barrel},
    {.tag = 0x79ff1c54, .kind = WeaponPartKind::Magazine},  {.tag = 0x32615483, .kind = WeaponPartKind::Magwell},
    {.tag = 0x4461aa29, .kind = WeaponPartKind::Stock},     {.tag = 0x85b25a13, .kind = WeaponPartKind::Grip},
    {.tag = 0x7b71efea, .kind = WeaponPartKind::Foregrip},  {.tag = 0x29c82683, .kind = WeaponPartKind::Light},
    {.tag = 0x66d7c874, .kind = WeaponPartKind::Light},     {.tag = 0xbf529e34, .kind = WeaponPartKind::Trigger},
    {.tag = 0xe748fb68, .kind = WeaponPartKind::Handguard}, {.tag = 0xb1ca3770, .kind = WeaponPartKind::Handguard},
    {.tag = 0xad1c2c84, .kind = WeaponPartKind::Handguard}, {.tag = 0x46c7ca83, .kind = WeaponPartKind::Handguard},
    {.tag = 0x6e818a20, .kind = WeaponPartKind::Handguard}, {.tag = 0x6eb313dd, .kind = WeaponPartKind::Handguard},
};

constexpr uint32_t optionalTag = 0x1e05e71f;

constexpr WeaponSlot lookSlots[] = {
    WeaponSlot::Camo,
    WeaponSlot::CamoLayout,
    WeaponSlot::Wood,
    WeaponSlot::Reticle,
    WeaponSlot::PrimaryMetalColour,
    WeaponSlot::SecondaryMetalColour,
    WeaponSlot::TertiaryMetalColour,
    WeaponSlot::InnerMetalColour,
    WeaponSlot::PrimaryPolymerColour,
    WeaponSlot::SecondaryPolymerColour,
    WeaponSlot::PrimaryMetalFinish,
    WeaponSlot::SecondaryMetalFinish,
    WeaponSlot::TertiaryMetalFinish,
    WeaponSlot::InnerMetalFinish,
    WeaponSlot::PrimaryPolymerFinish,
    WeaponSlot::SecondaryPolymerFinish,
};

bool contains(List<const WeaponSlot> slots, WeaponSlot slot) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const WeaponSlot other : slots) {
        if (other == slot) {
            return true;
        }
    }
    return false;
}

WeaponPart read(const CatalogItem &item, WeaponSlot slot) {
    WeaponPart part = {.id = item.id, .slot = slot};
    if (item.group == ItemGroup::Look) {
        part.kind = contains(lookSlots, slot) ? WeaponPartKind::Look : WeaponPartKind::Signature;
        part.isOptional = true;
        return part;
    }
    int32_t best = count(kindTags);
    visitTags(item, [&](uint32_t tag) {
        part.isOptional = part.isOptional || tag == optionalTag;
        for (int32_t kind = 0; kind < best; kind++) {
            if (kindTags[kind].tag == tag) {
                best = kind;
            }
        }
    });
    if (best < count(kindTags)) {
        part.kind = kindTags[best].kind;
    }
    return part;
}

/* Collects parts in the room that a caller gave. */
class PartWriter {
  public:
    explicit PartWriter(List<WeaponPart> room) : room_(room) {}

    [[nodiscard]] bool isFull() const { return used_ == room_.size(); }
    [[nodiscard]] List<WeaponPart> written() const { return {room_.begin(), used_}; }

    void add(const WeaponPart &part) {
        if (part && !isFull()) {
            room_[used_++] = part;
        }
    }

  private:
    List<WeaponPart> room_;
    int32_t used_ = 0;
};

/* --- The gun ------------------------------------------------------------------------------------ */

/* What holds the parts of a gun: the item inside it that has slots. Without one, its `info` is 0. */
OwnedItem holderOf(const Entity &owner, Weapon weapon) {
    OwnedItem holder = {};
    const InventoryData *all = Inventory(owner).data();
    if (!all) {
        return holder;
    }
    const ItemCatalog catalog;
    visitItems(all->items, all->count, mostItems, [&](const OwnedItem &item) {
        return itemOf(item) == static_cast<uint32_t>(weapon) && visitChildren(item, [&](const OwnedItem &child) {
                   if (memory::read<ItemType>(catalog.find(itemOf(child)).type).slotCount == 0) {
                       return false;
                   }
                   holder = child;
                   return true;
               });
    });
    return holder;
}

struct TypeSlot {
    WeaponSlot slot;
    uint32_t unknown[2];
};

struct TypePlace {
    WeaponSlot slot;
    uint32_t unknown;
};

/* The slots of a gun. */
class GunSlots {
  public:
    explicit GunSlots(uintptr_t type) {
        const auto info = memory::read<ItemType>(type);
        for (uint32_t i = 0; i < info.slotCount && i < mostSlots; i++) {
            slots_[size_++] = memory::read<TypeSlot>(info.slots + (i * sizeof(TypeSlot))).slot;
        }
    }

    [[nodiscard]] List<const WeaponSlot> all() const { return {slots_, size_}; }

    /* Adds an item once for every slot that it goes in. */
    void addFitting(const CatalogItem &item, PartWriter &parts) const {
        const auto info = memory::read<ItemType>(item.type);
        for (uint32_t i = 0; i < info.placeCount && i < mostSlots; i++) {
            const auto place = memory::read<TypePlace>(info.places + (i * sizeof(TypePlace)));
            if (contains(all(), place.slot)) {
                parts.add(read(item, place.slot));
            }
        }
    }

  private:
    WeaponSlot slots_[mostSlots] = {};
    int32_t size_ = 0;
};

/* --- Changes ------------------------------------------------------------------------------------ */

constexpr uint32_t customised = 0x644afcbe; /* the reason for a change, which the game does not announce */

/* Scripts mark each change with a class, of which the game only looks at the id. */
struct ChangeClass {
    uint64_t unknown[2];
    uint64_t id;
};

constexpr ChangeClass additionClass = {.unknown = {}, .id = 0xd21b3990df027728};
constexpr ChangeClass removalClass = {.unknown = {}, .id = 0x5c1d1191fbc36cf7};

/* An id as scripts have it, with the halves of each number swapped. */
struct ScriptId {
    uint32_t parts[4] = {};
};

ScriptId scriptIdOf(const OwnedItem &item) {
    return {
        .parts =
            {
                static_cast<uint32_t>(item.id[0] >> 32U),
                static_cast<uint32_t>(item.id[0]),
                static_cast<uint32_t>(item.id[1] >> 32U),
                static_cast<uint32_t>(item.id[1]),
            },
    };
}

struct Addition {
    const ChangeClass *type = &additionClass;
    uint32_t reason = customised;
    uint32_t unknown1[6] = {};
    uint32_t item = 0;
    int32_t amount = 1;
    ScriptId parent = {};
    WeaponSlot slot = WeaponSlot::None;
    uint32_t unknown2[2] = {};
    uintptr_t unknown3 = 0;
};

struct Removal {
    const ChangeClass *type = &removalClass;
    uint32_t reason = customised;
    uint32_t unknown[2] = {};
    uint32_t item = 0;
    ScriptId id = {};
    int64_t amount = 1;
};

static_assert(offsetof(Addition, item) == 0x24, "changes must match the game");
static_assert(offsetof(Addition, slot) == 0x3c, "changes must match the game");
static_assert(sizeof(Addition) == 0x50, "changes must match the game");
static_assert(offsetof(Removal, id) == 0x18, "changes must match the game");
static_assert(sizeof(Removal) == 0x30, "changes must match the game");

/* Several changes that the game makes together, or not at all. */
class InventoryChange {
  public:
    explicit InventoryChange(const Entity &owner) {
        if (const InventoryData *all = Inventory(owner).data(); all && areKnown(needs<Gun::partNeeds>)) {
            number_ = natives::inventoryChangeBegin.call<int32_t>(all->owner, customised, -1);
        }
    }

    void add(const WeaponPart &part, const OwnedItem &holder) {
        static Addition change;
        if (number_ >= 0) {
            change = {.item = part.id, .parent = scriptIdOf(holder), .slot = part.slot};
            natives::inventoryChangeAdd.call(number_, &change);
            isEmpty_ = false;
        }
    }

    void remove(const OwnedItem &item) {
        static Removal change;
        if (number_ >= 0) {
            change = {.item = itemOf(item), .id = scriptIdOf(item)};
            natives::inventoryChangeAdd.call(number_, &change);
            isEmpty_ = false;
        }
    }

    /* Returns false when the game refuses. */
    [[nodiscard]] bool commit() const {
        if (number_ < 0) {
            return false;
        }
        const auto request = natives::inventoryChangeCommit.call<uint32_t>(number_);
        return isEmpty_ || isAccepted(request);
    }

  private:
    bool isEmpty_ = true;
    int32_t number_ = -1;
};

} // namespace

const char *nameOf(const WeaponPart &part) {
    return gameText(itemTextKey(part.id, ItemText::Name));
}

const char *finishOf(const WeaponPart &part) {
    return gameText(itemTextKey(part.id, ItemText::Finish));
}

Gun::operator bool() const {
    return holderOf(owner_, weapon_).info != 0;
}

WeaponPart Gun::partIn(WeaponSlot slot) const {
    WeaponPart room[mostPartsOnGun];
    for (const WeaponPart &part : parts(room)) {
        if (part.slot == slot) {
            return part;
        }
    }
    return {};
}

List<WeaponPart> Gun::parts(List<WeaponPart> room) const {
    PartWriter parts(room);
    const ItemCatalog catalog;
    visitChildren(holderOf(owner_, weapon_), [&](const OwnedItem &part) {
        parts.add(read(catalog.find(itemOf(part)), part.slot));
        return false;
    });
    return parts.written();
}

List<WeaponPart> Gun::fittingParts(List<WeaponPart> room) const {
    PartWriter parts(room);
    const OwnedItem holder = holderOf(owner_, weapon_);
    if (holder.info == 0) {
        return {};
    }
    const ItemCatalog catalog;
    const GunSlots slots(catalog.find(itemOf(holder)).type);
    for (uint32_t i = 0; i < catalog.size() && !parts.isFull(); i++) {
        const CatalogItem item = catalog.at(i);
        if (item.group == ItemGroup::Attachment || item.group == ItemGroup::Look) {
            slots.addFitting(item, parts);
        }
    }
    return parts.written();
}

bool Gun::fit(List<const WeaponPart> parts) const {
    const OwnedItem holder = holderOf(owner_, weapon_);
    if (holder.info == 0) {
        return false;
    }
    InventoryChange change(owner_);
    for (const WeaponPart &part : parts) {
        const bool isThere = visitChildren(holder, [&](const OwnedItem &old) {
            if (old.slot != part.slot) {
                return false;
            }
            if (itemOf(old) != part.id) {
                change.remove(old);
            }
            return itemOf(old) == part.id;
        });
        if (!isThere) {
            change.add(part, holder);
        }
    }
    return change.commit();
}

bool Gun::takeOff(List<const WeaponSlot> slots) const {
    const OwnedItem holder = holderOf(owner_, weapon_);
    if (holder.info == 0) {
        return false;
    }
    InventoryChange change(owner_);
    visitChildren(holder, [&](const OwnedItem &part) {
        if (contains(slots, part.slot)) {
            change.remove(part);
        }
        return false;
    });
    return change.commit();
}

bool Gun::useParts() const {
    static ScriptId id;
    const InventoryData *all = Inventory(owner_).data();
    bool isAnyNew = false;
    visitChildren(holderOf(owner_, weapon_), [&](const OwnedItem &part) {
        if ((part.state & inUse) == 0) {
            id = scriptIdOf(part);
            natives::inventoryUseItem.call(all->owner, &id, true, customised);
            isAnyNew = true;
        }
        return false;
    });
    return isAnyNew;
}

} // namespace ol
