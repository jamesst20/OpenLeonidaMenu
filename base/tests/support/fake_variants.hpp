#pragma once

#include "fake_texts.hpp"
#include "game.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <iterator>
#include <string>
#include <vector>

namespace ol::test {

/*
 * Special weapons, in tables like the game's:
 *
 *     FakeVariants variants;
 *     variants.add(5, Weapon::KloseK17, "Klose K17 Night Hawk");
 */
class FakeVariants {
  public:
    FakeVariants() { connect(); }

    FakeVariants(const FakeVariants &) = delete;
    FakeVariants &operator=(const FakeVariants &) = delete;

    /* Without a name when that is empty. */
    void add(uint32_t id, Weapon weapon, const std::string &name) {
        const uint32_t look = nextItem_++;
        addAssembly(id, weapon, {look});
        addItem(look, &lookType_);
        if (!name.empty()) {
            const uint32_t *key = &keys_.emplace_back(texts_.add(name));
            const Field *field = &fields_.emplace_back(Field{.kind = nameKind, .values = key, .count = 1});
            described_.push_back({.id = look, .fields = field, .fieldCount = 1});
        }
        connect();
    }

    /* An ordinary weapon with some parts, as the gun shop sells it. */
    void addOrdinary(uint32_t id, Weapon weapon) {
        const uint32_t part = nextItem_++;
        addAssembly(id, weapon, {part, part});
        addItem(part, &partType_);
        connect();
    }

    void unloadLast() {
        assemblies_.back().isLoaded = 0;
        connect();
    }

  private:
    static constexpr uint32_t nameKind = 0x73186832;
    static constexpr uint32_t weaponSlot = 0x10;
    static constexpr uint32_t partSlot = 0x20;

    struct Assembly {
        uint8_t unknown1[0x19];
        uint8_t isLoaded;
        uint8_t unknown2[2];
        uint32_t id;
        uint64_t unknown3;
        const void *weapon;
        uint32_t count;
        uint32_t capacity;
        const void *const *parts;
    };

    /* What stands for an item. */
    struct Asset {
        uint8_t unknown[0x1c];
        uint32_t id;
    };

    struct Table {
        uint8_t unknown[0x14];
        uint32_t count;
        const uint32_t *places;
    };

    struct Slot {
        uint32_t id;
        uint32_t unknown[2];
    };

    struct Place {
        uint32_t slot;
        uint32_t unknown;
    };

    struct Type {
        uint8_t unknown[0x18];
        const Slot *slots;
        uint64_t slotCount;
        const Place *places;
        uint64_t placeCount;
    };

    struct Item {
        uint32_t id;
        uint32_t unknown1;
        const Type *type;
        uint8_t unknown2[0x58];
    };

    struct Field {
        uint32_t kind;
        const uint32_t *values;
        uint16_t count;
    };

    struct DescribedItem {
        uint32_t id;
        uint8_t unknown1[0xc];
        const Field *fields;
        uint16_t fieldCount;
        uint8_t unknown2[0x16];
    };

    static_assert(offsetof(Assembly, isLoaded) == 0x19 && offsetof(Assembly, parts) == 0x38);
    static_assert(sizeof(Item) == 0x68 && sizeof(DescribedItem) == 0x30);

    const void *assetOf(uint32_t item) { return &assets_.emplace_back(Asset{.unknown = {}, .id = item}); }

    void addAssembly(uint32_t id, Weapon weapon, const std::vector<uint32_t> &items) {
        std::vector<const void *> &parts = parts_.emplace_back();
        std::ranges::transform(items, std::back_inserter(parts), [this](uint32_t item) { return assetOf(item); });
        const auto count = static_cast<uint32_t>(parts.size());
        assemblies_.push_back({
            .isLoaded = 1,
            .id = id,
            .weapon = assetOf(static_cast<uint32_t>(weapon)),
            .count = count,
            .capacity = count,
            .parts = parts.data(),
        });
        addItem(static_cast<uint32_t>(weapon), &weaponType_);
    }

    void addItem(uint32_t id, const Type *type) {
        const auto place = std::ranges::lower_bound(items_, id, {}, &Item::id);
        if (place == items_.end() || place->id != id) {
            items_.insert(place, {.id = id, .type = type});
        }
    }

    /* Makes all pointers right again. */
    void connect() {
        /* The game counts places in bytes from the start of its memory, and 0 is none. */
        places_.clear();
        for (size_t i = 0; i < assemblies_.size(); i++) {
            places_.push_back(static_cast<uint32_t>((i + 1) * sizeof(Assembly)));
        }
        memory_ = reinterpret_cast<uintptr_t>(assemblies_.data()) - sizeof(Assembly);
        table_.count = static_cast<uint32_t>(places_.size());
        table_.places = places_.data();

        const void *items = items_.data();
        const void *described = described_.data();
        const auto itemCount = static_cast<uint16_t>(items_.size());
        const auto describedCount = static_cast<uint16_t>(described_.size());
        std::memcpy(catalog_ + 0x58, &items, sizeof items);
        std::memcpy(catalog_ + 0x60, &itemCount, sizeof itemCount);
        std::memcpy(catalog_ + 0x110, &described, sizeof described);
        std::memcpy(catalog_ + 0x118, &describedCount, sizeof describedCount);
        test::put(addresses::weaponVariants, &tablePointer_);
        test::put(addresses::assetMemory, &memory_);
        test::put(addresses::itemCatalog, &catalogPointer_);
    }

    FakeTexts texts_;
    std::vector<Assembly> assemblies_;
    std::deque<std::vector<const void *>> parts_;
    std::deque<Asset> assets_;
    std::deque<uint32_t> keys_;
    std::deque<Field> fields_;
    std::vector<uint32_t> places_;
    std::vector<Item> items_;
    std::vector<DescribedItem> described_;
    uint32_t nextItem_ = 100;

    Slot slot_ = {.id = weaponSlot, .unknown = {}};
    Place inWeapon_ = {.slot = weaponSlot, .unknown = 0};
    Place inParts_ = {.slot = partSlot, .unknown = 0};
    Type weaponType_ = {.unknown = {}, .slots = &slot_, .slotCount = 1, .places = nullptr, .placeCount = 0};
    Type lookType_ = {.unknown = {}, .slots = nullptr, .slotCount = 0, .places = &inWeapon_, .placeCount = 1};
    Type partType_ = {.unknown = {}, .slots = nullptr, .slotCount = 0, .places = &inParts_, .placeCount = 1};

    Table table_ = {};
    const Table *tablePointer_ = &table_;
    uintptr_t memory_ = 0;
    alignas(8) uint8_t catalog_[0x120] = {};
    const void *catalogPointer_ = catalog_;
};

} // namespace ol::test
