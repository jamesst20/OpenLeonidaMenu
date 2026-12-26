#pragma once

#include "core/outfit_abi.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"
#include "game.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <iterator>
#include <vector>

namespace ol::test {

/*
 * The clothes of the player, which natives change like in the game:
 *
 *     FakeWardrobe wardrobe;
 *     wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
 *     wardrobe.wear({Cap});
 */
class FakeWardrobe {
  public:
    static constexpr uint32_t garment = 0xc2286f01;
    static constexpr uint32_t body = 0xb9b40a57;

    static constexpr uint32_t men = 0xba83522e;
    static constexpr uint32_t women = 0x207ec4af;

    static constexpr uint32_t tattoo = 0x81da4472;
    static constexpr uint32_t usualStyle = 0x44e21c90;

    FakeWardrobe() {
        current_ = this;
        connect();
    }

    FakeWardrobe(const FakeWardrobe &) = delete;
    FakeWardrobe &operator=(const FakeWardrobe &) = delete;

    /* A piece that exists, but that no shop has. */
    void add(uint32_t id, ClothesSlot slot) {
        pieces_.push_back({.id = id, .slot = slot});
        connect();
    }

    void sell(uint32_t id, ClothesSlot slot, uint32_t tag = 0, uint32_t group = garment, uint32_t kind = 0) {
        const auto place = std::ranges::find_if(items_, [id](const Item &item) { return item.id >= id; });
        items_.insert(place, {.id = id, .group = group, .kind = {kind}, .tag = {tag, 0}});
        add(id, slot);
    }

    /* A garment has its colour as the name of the item. */
    void name(uint32_t id, const std::string &garmentName, const std::string &colour) {
        const auto place = std::ranges::find_if(described_, [id](const Described &item) { return item.id >= id; });
        described_.insert(place, {.id = id,
                                  .keys = {texts_.add(colour), texts_.add(garmentName)},
                                  .fields = {{.kind = colourField}, {.kind = garmentField}}});
        connect();
    }

    void wear(const std::vector<uint32_t> &ids) {
        worn_.clear();
        std::ranges::transform(ids, std::back_inserter(worn_),
                               [](uint32_t id) { return StyledPiece{.id = id, .style = usualStyle}; });
        connect();
    }

    [[nodiscard]] std::vector<uint32_t> worn() const {
        std::vector<uint32_t> ids;
        std::ranges::transform(worn_, std::back_inserter(ids), &StyledPiece::id);
        std::ranges::sort(ids);
        return ids;
    }

    [[nodiscard]] uint32_t styleOf(uint32_t id) const {
        const auto piece = std::ranges::find(worn_, id, &StyledPiece::id);
        return piece == worn_.end() ? 0 : piece->style;
    }

    bool hasRoom = true;  /* for another draft */
    bool isLoaded = true; /* whether the game has what it needs for new outfits */
    int32_t drafts = 0;   /* that nobody has freed */

  private:
    static constexpr uint32_t draftNumber = 0x00050001;
    static constexpr uint32_t noDraft = 0x0000ffff;
    static constexpr uint32_t colourField = 0x73186832;
    static constexpr uint32_t garmentField = 0x00dca6e6;
    static constexpr uint64_t outfitId = 0x1122334455667788;
    static constexpr uint32_t outfitVariant = 7;

    struct StyledPiece {
        uint32_t id;
        uint32_t style;
    };

    struct Item {
        uint32_t id;
        uint32_t group;
        uint32_t kind[8];
        uint32_t tag[2];
    };

    struct Field {
        uint32_t kind;
        const uint32_t *values;
        uint16_t count;
    };

    struct Described {
        uint32_t id;
        uint32_t keys[2];
        Field fields[2];
    };

    struct DescribedEntry {
        uint32_t id;
        uint8_t unknown1[0xc];
        const Field *fields;
        uint16_t fieldCount;
        uint8_t unknown2[0x16];
    };

    struct Entry {
        uint32_t id;
        uint32_t unknown1;
        const uint32_t *type;
        uint64_t unknown2;
        uint32_t group;
        uint8_t unknown3[0x1c];
        const uint32_t *tags;
        uint16_t tagCount;
        uint8_t unknown4[0x26];
    };

    struct Piece {
        uint32_t id;
        uint8_t unknown1[0x14];
        ClothesSlot slot;
        uint8_t unknown2[0x3c];
    };

    struct Group {
        uint8_t states[16];
        uint32_t entries[16][3];
    };

    struct Table {
        uint8_t unknown[0x10];
        const Piece *pieces;
        uint32_t groupCount;
        const Group *groups;
    };

    struct WornEntry {
        const void *info;
        const StyledPiece *choice;
        uint8_t unknown[0x18];
    };

    struct WornGroup {
        WornEntry entries[3];
    };

    struct Look {
        uint8_t unknown[0x160];
        uint32_t count;
        const WornGroup *groups[64];
    };

    struct Draft {
        uint64_t id;
        uint32_t variant;
        uint8_t unknown1[0x40];
        uint32_t count;
        const StyledPiece *pieces;
        uint8_t unknown2[0x28];
    };

    using UnusedOptions = detail::OutfitLoadOptions;

    static_assert(sizeof(DescribedEntry) == 0x30);
    static_assert(sizeof(Entry) == 0x68);
    static_assert(sizeof(Draft) == 0x80);
    static_assert(offsetof(Look, groups) == 0x168);
    static_assert(offsetof(Table, groups) == 0x20);

    /* Makes all pointers right again. */
    void connect() {
        entries_.clear();
        for (const Item &item : items_) {
            entries_.push_back({
                .id = item.id,
                .type = item.kind,
                .group = item.group,
                .tags = item.tag,
                .tagCount = 1,
            });
        }
        describedEntries_.clear();
        for (Described &item : described_) {
            item.fields[0].values = &item.keys[0];
            item.fields[1].values = &item.keys[1];
            item.fields[0].count = 1;
            item.fields[1].count = 1;
            describedEntries_.push_back({.id = item.id, .fields = item.fields, .fieldCount = 2});
        }
        const void *described = describedEntries_.data();
        const auto describedCount = static_cast<uint16_t>(describedEntries_.size());
        std::memcpy(catalog_ + 0x110, &described, sizeof described);
        std::memcpy(catalog_ + 0x118, &describedCount, sizeof describedCount);

        groups_.assign((pieces_.size() / 8) + 1, {});
        for (Group &group : groups_) {
            std::ranges::fill(group.states, 0x80);
        }
        for (uint32_t i = 0; i < pieces_.size(); i++) {
            groups_[i / 8].states[i % 8] = 1;
            groups_[i / 8].entries[i % 8][0] = pieces_[i].id;
            groups_[i / 8].entries[i % 8][1] = i;
        }
        table_ = {
            .pieces = pieces_.data(), .groupCount = static_cast<uint32_t>(groups_.size()), .groups = groups_.data()};

        wornGroups_.assign((worn_.size() / 3) + 1, {});
        look_.count = static_cast<uint32_t>(worn_.size());
        for (uint32_t i = 0; i < worn_.size(); i++) {
            wornGroups_[i / 3].entries[i % 3].choice = &worn_[i];
            look_.groups[i / 3] = &wornGroups_[i / 3];
        }
        drafts_[1].count = static_cast<uint32_t>(draft_.size());
        drafts_[1].pieces = draft_.data();

        const void *entries = entries_.data();
        const auto count = static_cast<uint16_t>(entries_.size());
        const uint32_t number = 5;
        std::memcpy(catalog_ + 0x58, &entries, sizeof entries);
        std::memcpy(catalog_ + 0x60, &count, sizeof count);
        std::memcpy(fake::playerObject + 0x9c, &number, sizeof number);
        test::put(values::entityId, 0x9c);
        test::put(addresses::itemCatalog, &catalogPointer_);
        test::put(addresses::outfitPieces, &table_);
        test::put(addresses::outfitPieceFind, find);
        test::put(
            addresses::personLook,
            +[](uint32_t) -> uintptr_t { return reinterpret_cast<uintptr_t>(&current_->look_); });
        test::put(addresses::outfitDrafts, drafts_);
        test::put(addresses::outfitDraftLoad, load);
        test::put(natives::outfitDraftCreate, create);
        test::put(natives::outfitDraftCopy, copy);
        test::put(natives::outfitDraftAdd, addToDraft);
        test::put(natives::outfitDraftRemove, removeFromDraft);
        test::put(natives::outfitDraftFree, +[](NativeContext *) { current_->drafts--; });
        test::put(
            natives::outfitLoaded, +[](NativeContext *context) {
                context->result[0].u = current_->isLoaded && context->args[0].u == outfitId;
            });
        test::put(natives::pedWear, dress);
    }

    static uintptr_t find(uintptr_t /*table*/, uint32_t id) {
        const auto piece = std::ranges::find(current_->pieces_, id, &Piece::id);
        return piece == current_->pieces_.end() ? 0 : reinterpret_cast<uintptr_t>(&*piece);
    }

    static void create(NativeContext *context) {
        context->result[0].u = current_->hasRoom ? draftNumber : noDraft;
        current_->drafts += current_->hasRoom ? 1 : 0;
        current_->draft_.clear();
        current_->connect();
    }

    static void copy(NativeContext *context) {
        current_->draft_ = current_->worn_;
        current_->connect();
        context->result[0].u = 1;
    }

    /* Another style of the same piece replaces the one before. */
    static void addToDraft(NativeContext *context) {
        const uint64_t added = context->args[1].u;
        const StyledPiece piece = {.id = static_cast<uint32_t>(added), .style = static_cast<uint32_t>(added >> 32U)};
        std::erase_if(current_->draft_, [piece](const StyledPiece &other) { return other.id == piece.id; });
        current_->draft_.push_back(piece);
        current_->connect();
        context->result[0].u = find(0, piece.id) != 0;
    }

    static void removeFromDraft(NativeContext *context) {
        const auto id = static_cast<uint32_t>(context->args[1].u);
        std::erase_if(current_->draft_, [id](const StyledPiece &piece) { return piece.id == id; });
        current_->connect();
    }

    static bool load(uint32_t draft, int32_t options, UnusedOptions /*unused*/) {
        current_->drafts_[1].id = outfitId;
        current_->drafts_[1].variant = outfitVariant;
        return draft == draftNumber && options == 6;
    }

    static void dress(NativeContext *context) {
        if (context->args[2].u == outfitId && context->args[3].u == outfitVariant) {
            current_->worn_ = current_->draft_;
            current_->connect();
        }
    }

    static inline FakeWardrobe *current_ = nullptr;

    std::deque<Item> items_; /* sorted by id */
    std::vector<Entry> entries_;
    FakeTexts texts_;
    std::deque<Described> described_; /* sorted by id */
    std::vector<DescribedEntry> describedEntries_;
    std::vector<Piece> pieces_;
    std::vector<Group> groups_;
    std::vector<StyledPiece> worn_;
    std::vector<StyledPiece> draft_;
    std::vector<WornGroup> wornGroups_;
    Table table_ = {};
    Look look_ = {};
    Draft drafts_[2] = {};
    alignas(8) uint8_t catalog_[0x120] = {};
    const void *catalogPointer_ = catalog_;
};

} // namespace ol::test
