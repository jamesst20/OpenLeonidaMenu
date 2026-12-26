#pragma once

#include "fake_natives.hpp"
#include "game.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <iterator>
#include <utility>
#include <vector>

namespace ol::test {

/*
 * A gun of the player, with parts that natives change like in the game:
 *
 *     FakeGun gun(Weapon::KloseK17);
 *     gun.sell(Sight, WeaponSlot{0x10}, FakeGun::attachment, {FakeGun::optic});
 *     gun.wear({Sight});
 */
class FakeGun {
  public:
    static constexpr uint32_t attachment = 0xc38fd3ef;
    static constexpr uint32_t look = 0x2740fceb;
    static constexpr uint32_t unusual = 0xdd245b9c; /* items that are not for players */

    static constexpr uint32_t optic = 0xd8fb41ab;
    static constexpr uint32_t muzzle = 0x862fea23;
    static constexpr uint32_t optional = 0x1e05e71f;

    explicit FakeGun(Weapon weapon) {
        current_ = this;
        addItem(static_cast<uint32_t>(weapon), 1, {});
        addItem(holderId, attachment, {});
        gun_.info = infoOf(static_cast<uint32_t>(weapon));
        holder_.info = infoOf(holderId);
        connect();
    }

    FakeGun(const FakeGun &) = delete;
    FakeGun &operator=(const FakeGun &) = delete;

    /* Puts a part in the catalog, and gives the gun its slot. */
    void sell(uint32_t id, WeaponSlot slot, uint32_t group, std::vector<uint32_t> tags = {}) {
        std::vector<Tag> all;
        std::ranges::transform(tags, std::back_inserter(all), [](uint32_t tag) { return Tag{.id = tag}; });
        addItem(id, group, all).places.push_back({.slot = slot});
        slots_.push_back({.slot = slot});
        connect();
    }

    /* What is on the gun. */
    void wear(const std::vector<uint32_t> &parts) {
        worn_.clear();
        for (const uint32_t id : parts) {
            put(id, itemOf(id).places.front().slot);
            worn_.back().state = inUse;
        }
        connect();
    }

    [[nodiscard]] std::vector<uint32_t> worn() const {
        std::vector<uint32_t> ids;
        std::ranges::transform(worn_, std::back_inserter(ids), [](const Owned &part) { return part.info[2]; });
        std::ranges::sort(ids);
        return ids;
    }

    /* Which of those the game shows. */
    [[nodiscard]] std::vector<uint32_t> used() const {
        std::vector<uint32_t> ids;
        for (const Owned &part : worn_) {
            if (part.state == inUse) {
                ids.push_back(part.info[2]);
            }
        }
        std::ranges::sort(ids);
        return ids;
    }

    void refuse() { refuses_ = true; }

    int32_t commits = 0;

  private:
    static constexpr uint32_t holderId = 0x777;
    static constexpr uint32_t refused = 9;
    static constexpr uint32_t inUse = 1;
    static constexpr int32_t change = 3;
    static constexpr uint32_t inventoryId = 0xc0000003;

    struct Tag {
        uint32_t id = 0;
        uint32_t unknown = 0;
    };

    struct Place {
        WeaponSlot slot = WeaponSlot::None;
        uint32_t unknown = 0;
    };

    struct Slot {
        WeaponSlot slot = WeaponSlot::None;
        uint32_t unknown[2] = {};
    };

    struct Type {
        uint8_t unknown1[0x18];
        const Slot *slots;
        uint64_t slotCount;
        const Place *places;
        uint64_t placeCount;
    };

    struct Entry {
        uint32_t id;
        uint32_t unknown1;
        const Type *type;
        uint64_t unknown2;
        uint32_t group;
        uint8_t unknown3[0x1c];
        const Tag *tags;
        uint16_t tagCount;
        uint8_t unknown4[0x26];
    };

    struct Item {
        uint32_t id = 0;
        uint32_t group = 0;
        std::vector<Tag> tags;
        std::vector<Place> places;
        Type type = {};
    };

    struct Owned {
        uint64_t unknown1;
        Owned *const *children;
        uint64_t childCount;
        uint64_t amount;
        uint64_t id[2];
        uint64_t unknown2;
        const uint32_t *info; /* the third number is the id of the item */
        WeaponSlot slot;
        uint32_t state;
    };

    static_assert(sizeof(Entry) == 0x68);
    static_assert(offsetof(Owned, slot) == 0x40);

    Item &addItem(uint32_t id, uint32_t group, std::vector<Tag> tags) {
        const auto place = std::ranges::find_if(items_, [id](const Item &item) { return item.id >= id; });
        return *items_.insert(place, {.id = id, .group = group, .tags = std::move(tags), .places = {}});
    }

    Item &itemOf(uint32_t id) {
        return *std::ranges::find_if(items_, [id](const Item &item) { return item.id == id; });
    }

    const uint32_t *infoOf(uint32_t id) { return infos_.emplace_back(std::vector<uint32_t>{0, 0, id, 0}).data(); }

    void put(uint32_t id, WeaponSlot slot) {
        lastId_++;
        worn_.push_back({.id = {(uint64_t{lastId_} << 32U) | 1U, 0xabcd}, .info = infoOf(id), .slot = slot});
    }

    /* Makes all pointers right again. */
    void connect() {
        entries_.clear();
        for (Item &item : items_) {
            item.type.places = item.places.data();
            item.type.placeCount = item.places.size();
            if (item.id == holderId) {
                item.type.slots = slots_.data();
                item.type.slotCount = slots_.size();
            }
            entries_.push_back({
                .id = item.id,
                .type = &item.type,
                .group = item.group,
                .tags = item.tags.data(),
                .tagCount = static_cast<uint16_t>(item.tags.size()),
            });
        }
        wornPointers_.clear();
        std::ranges::transform(worn_, std::back_inserter(wornPointers_), [](Owned &part) { return &part; });
        holder_.children = wornPointers_.data();
        holder_.childCount = wornPointers_.size();
        holder_.id[0] = 0x1122334455667788;
        gun_.children = &holderPointer_;
        gun_.childCount = 1;
        bag_.owner = inventoryId;
        bag_.items = reinterpret_cast<uintptr_t>(&gunPointer_);
        bag_.count = 1;

        const void *entries = entries_.data();
        const auto count = static_cast<uint16_t>(entries_.size());
        const InventoryData *bag = &bag_;
        const uint32_t number = 5;
        std::memcpy(catalog_ + 0x58, &entries, sizeof entries);
        std::memcpy(catalog_ + 0x60, &count, sizeof count);
        std::memcpy(component_ + 0x18, &bag, sizeof bag);
        std::memcpy(fake::playerObject + 0x9c, &number, sizeof number);
        test::put(values::entityId, 0x9c);
        test::put(addresses::itemCatalog, &catalogPointer_);
        test::put(addresses::noRequest, &refusedRequest_);
        test::put(addresses::inventoryOf, +[](uint32_t) { return reinterpret_cast<uintptr_t>(current_->component_); });
        test::put(natives::inventoryChangeBegin, begin);
        test::put(natives::inventoryChangeAdd, add);
        test::put(natives::inventoryChangeCommit, commit);
        test::put(natives::inventoryUseItem, use);
    }

    static void begin(NativeContext *context) {
        current_->next_ = current_->worn_;
        context->result[0].i =
            context->args[0].u == uint64_t{inventoryId} || context->args[0].i == int32_t(inventoryId) ? change : -1;
    }

    static void add(NativeContext *context) {
        const auto *what = static_cast<const uint8_t *>(context->args[1].p);
        const uint64_t *type = nullptr;
        std::memcpy(&type, what, sizeof type);
        if (context->args[0].i == change && type[2] == 0xd21b3990df027728) {
            current_->addPart(what);
        } else if (context->args[0].i == change && type[2] == 0x5c1d1191fbc36cf7) {
            current_->removePart(what);
        }
    }

    static uint32_t numberAt(const uint8_t *data, size_t place) {
        uint32_t value = 0;
        std::memcpy(&value, data + place, sizeof value);
        return value;
    }

    /* The game has the halves of such an id the other way round. */
    static uint64_t idAt(const uint8_t *data, size_t place) {
        return (uint64_t{numberAt(data, place)} << 32U) | numberAt(data, place + 4);
    }

    void addPart(const uint8_t *what) {
        if (idAt(what, 0x2c) == holder_.id[0] && numberAt(what, 0x28) == 1) {
            std::swap(worn_, next_);
            put(numberAt(what, 0x24), static_cast<WeaponSlot>(numberAt(what, 0x3c)));
            std::swap(worn_, next_);
        }
    }

    void removePart(const uint8_t *what) {
        std::erase_if(next_, [what](const Owned &part) {
            return part.id[0] == idAt(what, 0x18) && part.info[2] == numberAt(what, 0x14);
        });
    }

    static void commit(NativeContext *context) {
        const bool isSame = current_->next_.size() == current_->worn_.size() &&
                            std::ranges::equal(current_->next_, current_->worn_, {}, &Owned::info, &Owned::info);
        current_->commits++;
        context->result[0].i = refused;
        if (!isSame && !current_->refuses_) {
            context->result[0].i = 1;
            current_->worn_ = current_->next_;
            current_->connect();
        }
    }

    static void use(NativeContext *context) {
        const uint64_t id = idAt(static_cast<const uint8_t *>(context->args[1].p), 0);
        for (Owned &part : current_->worn_) {
            if (part.id[0] == id) {
                part.state = context->args[2].u != 0 ? inUse : 0;
            }
        }
    }

    static inline FakeGun *current_ = nullptr;

    std::deque<Item> items_;
    std::deque<std::vector<uint32_t>> infos_;
    std::vector<Slot> slots_;
    std::vector<Entry> entries_;
    std::vector<Owned> worn_;
    std::vector<Owned> next_; /* once the change is made */
    std::vector<Owned *> wornPointers_;
    uint32_t lastId_ = 0;
    bool refuses_ = false;
    uint32_t refusedRequest_ = refused;

    Owned gun_ = {};
    Owned holder_ = {};
    Owned *gunPointer_ = &gun_;
    Owned *holderPointer_ = &holder_;
    InventoryData bag_ = {};
    alignas(8) uint8_t component_[0x20] = {};
    alignas(8) uint8_t catalog_[0x120] = {};
    const void *catalogPointer_ = catalog_;
};

} // namespace ol::test
