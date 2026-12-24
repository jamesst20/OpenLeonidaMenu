#pragma once

#include "ol/memory.hpp"
#include "ol/native.hpp"

/* What the game knows about its items: weapons and their parts, clothes and everything else. */

namespace ol {

enum class ItemGroup : uint32_t {
    None = 0,
    Attachment = 0xc38fd3ef, /* of a gun */
    Look = 0x2740fceb,       /* of a gun */
    Garment = 0xc2286f01,    /* in one colour */
    Body = 0xb9b40a57,       /* hair, tattoos, nails and so on */
};

/* An item in the game's catalog, where they are sorted by id. */
struct CatalogItem {
    uint32_t id;
    uint8_t unknown1[0x4];
    uintptr_t type;
    uint8_t unknown2[0x8];
    ItemGroup group;
    uint8_t unknown3[0xc];
    uint64_t model; /* what it looks like in the world, or 0 */
    uint8_t unknown4[0x8];
    uintptr_t tags;
    uint16_t tagCount;
    uint8_t unknown5[0x26];
};

static_assert(offsetof(CatalogItem, group) == 0x18, "the item catalog must match the game");
static_assert(offsetof(CatalogItem, model) == 0x28, "the item catalog must match the game");
static_assert(offsetof(CatalogItem, tags) == 0x38, "the item catalog must match the game");
static_assert(sizeof(CatalogItem) == 0x68, "the item catalog must match the game");

/* What several items have in common: the slots that they have, and those that they go in. */
struct ItemType {
    uint8_t unknown1[0x18];
    uintptr_t slots;
    uint16_t slotCount;
    uint8_t unknown2[0x6];
    uintptr_t places;
    uint16_t placeCount;
};

struct ItemTag {
    uint32_t id;
    uint32_t unknown;
};

static_assert(offsetof(ItemType, places) == 0x28, "the item catalog must match the game");

class ItemCatalog {
  public:
    ItemCatalog()
        : catalog_(memory::readPointer(addresses::itemCatalog.get())),
          items_(catalog_ ? memory::readPointer(catalog_ + 0x58) : 0),
          size_(items_ ? memory::read<uint16_t>(catalog_ + 0x60) : 0) {}

    [[nodiscard]] uint32_t size() const { return size_; }

    [[nodiscard]] CatalogItem at(uint32_t index) const {
        return memory::read<CatalogItem>(items_ + (index * sizeof(CatalogItem)));
    }

    /* Or an empty one. */
    [[nodiscard]] CatalogItem find(uint32_t id) const {
        uint32_t first = 0;
        uint32_t end = size_;
        while (first < end) {
            const uint32_t middle = first + ((end - first) / 2);
            const CatalogItem found = at(middle);
            if (found.id == id) {
                return found;
            }
            if (found.id < id) {
                first = middle + 1;
            } else {
                end = middle;
            }
        }
        return {};
    }

  private:
    uintptr_t catalog_;
    uintptr_t items_;
    uint32_t size_;
};

inline constexpr uint32_t mostTags = 32; /* of one item */

template <typename Visit> void visitTags(const CatalogItem &item, Visit visit) {
    for (uint32_t i = 0; i < item.tagCount && i < mostTags; i++) {
        visit(memory::read<ItemTag>(item.tags + (i * sizeof(ItemTag))).id);
    }
}

} // namespace ol
