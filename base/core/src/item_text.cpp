#include "core/item_text.hpp"

#include "ol/memory.hpp"
#include "ol/native.hpp"

namespace ol {

namespace {

/* The items of the game that have texts, sorted by id. */
constexpr uintptr_t describedItems = 0x110;
constexpr uintptr_t describedCount = 0x118;

struct DescribedItem {
    uint32_t id;
    uint8_t unknown1[0xc];
    uintptr_t fields;
    uint16_t fieldCount;
    uint8_t unknown2[0x16];
};

static_assert(sizeof(DescribedItem) == 0x30, "described items must match the game");

struct ItemField {
    ItemText kind;
    uintptr_t values;
    uint16_t count;
};

static_assert(sizeof(ItemField) == 0x18, "the fields of items must match the game");

uint32_t textKeyIn(const DescribedItem &item, ItemText text) {
    for (uint32_t i = 0; i < item.fieldCount; i++) {
        const auto field = memory::read<ItemField>(item.fields + (i * sizeof(ItemField)));
        if (field.kind == text && field.count != 0) {
            return memory::read<uint32_t>(field.values);
        }
    }
    return 0;
}

} // namespace

uint32_t itemTextKey(uint32_t item, ItemText text) {
    const uintptr_t catalog = memory::readPointer(addresses::itemCatalog.get());
    const uintptr_t items = catalog ? memory::readPointer(catalog + describedItems) : 0;
    uint32_t first = 0;
    uint32_t end = items ? memory::read<uint16_t>(catalog + describedCount) : 0;
    while (first < end) {
        const uint32_t middle = first + ((end - first) / 2);
        const auto found = memory::read<DescribedItem>(items + (middle * sizeof(DescribedItem)));
        if (found.id == item) {
            return textKeyIn(found, text);
        }
        if (found.id < item) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return 0;
}

} // namespace ol
