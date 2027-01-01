#pragma once

#include "core/outfit_abi.hpp"
#include "fake_natives.hpp"
#include "fake_pictures.hpp"
#include "fake_texts.hpp"
#include "game.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <deque>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ol::test {

/*
 * The clothes of the player, which natives change like in the game:
 *
 *     FakeWardrobe wardrobe;
 *     wardrobe.sell(Cap, ClothesSlot::Hats, FakeWardrobe::men);
 *     wardrobe.wear({Cap});
 *
 * Others wear the same too, unless they get clothes of their own: wardrobe.wear(person, {Cap});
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

    /* The ways to wear a piece, which the game lists with its pattern. */
    void setStylesOf(uint32_t id, const std::vector<uint32_t> &styles) {
        constexpr uint32_t allStyles = 0x1c65c1aa;
        const uint32_t pattern = 0x70000000 | id;
        pieceWith(id).pattern = pattern;
        pieces_.push_back({.id = pattern});
        describe(pattern, allStyles, styles);
        connect();
    }

    /* Shoes are of a family, which decides what they go with. */
    static constexpr uint32_t motocrossBoots = 0xb0bac176;
    static constexpr uint32_t kneeHighBoots = 0xfd50d676;

    void setFamilyOf(uint32_t id, uint32_t family) { describe(id, 0xa9473ab4, {family}); }

    void setColourOf(uint32_t id, ClothesColour colour) { describe(id, 0xe60617ae, {static_cast<uint32_t>(colour)}); }

    /* What the game says about a piece, such as that it hides the face. */
    void setTagsOf(uint32_t id, const std::vector<uint32_t> &tags) { describe(id, allTags, tags); }

    /* The same for one of the ways to wear it, which are set before with setStylesOf. */
    static constexpr uint32_t open = 0x74077ca0;

    void setTagsOfStyle(uint32_t id, uint32_t style, const std::vector<uint32_t> &tags) {
        Piece &pattern = pieceWith(pieceWith(id).pattern);
        std::vector<Way> &ways = ways_[pattern.id];
        ways.push_back({.style = style, .properties = keep(allTags, tags), .propertyCount = 1});
        pattern.ways = ways.data();
        pattern.wayCount = static_cast<uint32_t>(ways.size());
    }

    /* A way to wear a piece that is of a kind of its own, and not of the kind of its slot. */
    void setKindOfStyle(uint32_t id, uint32_t style, uint32_t kind) {
        Piece &pattern = pieceWith(pieceWith(id).pattern);
        std::vector<Way> &ways = ways_[pattern.id];
        ways.push_back({.style = style, .properties = keep(ownKind, {kind}), .propertyCount = 1});
        pattern.ways = ways.data();
        pattern.wayCount = static_cast<uint32_t>(ways.size());
    }

    /* The game never shows these two kinds together. A kind is a slot, or what a style has instead. */
    void setClash(uint32_t kind, uint32_t other) {
        clashingKinds_[kind].push_back(other);
        clashingKinds_[other].push_back(kind);
        connect();
    }

    void sell(uint32_t id, ClothesSlot slot, uint32_t tag = 0, uint32_t group = garment, uint32_t kind = 0) {
        const auto place = std::ranges::find_if(items_, [id](const Item &item) { return item.id >= id; });
        items_.insert(place, {.id = id, .group = group, .kind = {kind}, .tag = {tag, 0}});
        add(id, slot);
    }

    /* A garment has its colour as the name of the item. Garments of the same colour share that text. */
    void name(uint32_t id, const std::string &garmentName, const std::string &colour) {
        const auto [colourText, isNew] = colourTexts_.try_emplace(colour, 0);
        if (isNew) {
            colourText->second = texts_.add(colour);
        }
        const auto place = std::ranges::find_if(described_, [id](const Described &item) { return item.id >= id; });
        described_.insert(place, {.id = id,
                                  .keys = {colourText->second, texts_.add(garmentName)},
                                  .fields = {{.kind = colourField}, {.kind = garmentField}}});
        connect();
    }

    /* For a garment that has a name. */
    void addPicture(uint32_t id, uint64_t texture) {
        std::ranges::find(described_, id, &Described::id)->picture = {.texture = texture};
        connect();
    }

    void wear(const std::vector<uint32_t> &ids) {
        player_.pieces = styled(ids);
        connect();
    }

    /* As an outfit of the game, which they can get back while it is loaded. */
    void wear(const Entity &person, const std::vector<uint32_t> &ids) {
        Wearer &wearer = others_[person.handle().lo];
        std::memcpy(&wearer.number, reinterpret_cast<const uint8_t *>(person.object()) + entityIdField,
                    sizeof wearer.number);
        wearer.own = styled(ids);
        wearer.pieces = wearer.own;
        wearer.wearOutfit({.id = ownOutfitId + person.handle().lo, .variant = outfitVariant});
        countLoads();
        connect();
    }

    /* The game takes it into an outfit, but nobody has it on afterwards. */
    void dropWhenWorn(uint32_t id) { dropped_.push_back(id); }

    /* Makes these clothes an outfit of the game. The game only knows some pieces while that outfit is loaded or worn.
     */
    void wearOutfit(const std::vector<uint32_t> &ids, const std::vector<uint32_t> &onlyInOutfit) {
        onlyInOutfit_ = onlyInOutfit;
        player_.wearOutfit({.id = gameOutfitId, .variant = outfitVariant});
        test::put(
            addresses::outfitLoad,
            +[](const detail::GameOutfit *, int32_t, void *, UnusedOptions) { current_->loads++; });
        test::put(addresses::outfitRelease, +[](const detail::GameOutfit *) { current_->loads--; });
        wear(ids);
    }

    /* Gives a piece to an outfit of somebody else. The game only knows the piece while that outfit is loaded. */
    void lend(uint32_t id, ClothesSlot slot, uint64_t model, uint32_t variant) {
        lenders_.push_back({.model = model, .variant = variant, .piece = id});
        test::put(addresses::outfitFind, findOutfit);
        countLoads();
        add(id, slot);
    }

    /* The clothes that belong to a model, as its first outfit. */
    void setOutfitOf(uint64_t model, const std::vector<uint32_t> &ids) {
        modelOutfits_[model << 32U] = styled(ids);
        test::put(addresses::outfitFind, findOutfit);
        countLoads();
    }

    /* Another way to wear a piece that is worn. */
    void restyle(uint32_t id, uint32_t style) {
        std::ranges::find(player_.pieces, id, &StyledPiece::id)->style = style;
    }

    /* A picture that a piece has in one style, unless `style` is none of its own. 0 for none. */
    void setPictureOf(uint32_t id, uint64_t look, uint32_t style = usualStyle) {
        std::vector<Way> &ways = ways_[id];
        std::erase_if(ways, [style](const Way &way) { return way.style == style; });
        ways.push_back({.style = style, .looks = {look, 0, 0, 0}});
        Piece &piece = pieceWith(id);
        piece.ways = ways.data();
        piece.wayCount = static_cast<uint32_t>(ways.size());
        piece.wayRoom = piece.wayCount;
    }

    /* Anything that the game says about a piece. */
    void say(uint32_t id, uint32_t key, const std::vector<uint32_t> &values) { describe(id, key, values); }

    void setPatternOf(uint32_t id, uint32_t pattern) { pieceWith(id).pattern = pattern; }
    [[nodiscard]] uint32_t patternOf(uint32_t id) { return pieceWith(id).pattern; }

    /* What the game would show of a piece in an outfit that it makes now. */
    [[nodiscard]] uint64_t pictureOf(uint32_t id, uint32_t style = usualStyle) {
        uint64_t look = 0;
        for (auto at = find(0, id); at != 0 && look == 0; at = find(0, id)) {
            const Piece &piece = *reinterpret_cast<const Piece *>(at);
            for (uint32_t i = 0; i < piece.wayCount; i++) {
                look = piece.ways[i].style == style ? piece.ways[i].looks[0] : look;
            }
            id = piece.pattern;
        }
        return look;
    }

    /* What the player shows of a piece, which was made when nobody wore the same pieces yet. */
    [[nodiscard]] uint64_t shownPictureOf(uint32_t id) {
        const auto made = made_.find(player_.outfit.id);
        return made == made_.end() ? pictureOf(id) : made->second[id];
    }

    /* As when the game loads its pieces anew. */
    void forgetAddedPieces() {
        std::erase_if(pieces_, [this](const Piece &piece) { return added_.contains(piece.id); });
        added_.clear();
        for (Piece &piece : pieces_) {
            piece.wayCount = piece.wayRoom;
            piece.propertyCount = piece.propertyRoom;
        }
        connect();
    }

    [[nodiscard]] size_t addedPieces() const { return added_.size(); }

    /* As when the game has loaded so many pieces that only this many more fit: before it has to make its groups anew,
     * and into its room. */
    void leaveRoomFor(uint32_t entries, uint32_t pieces) {
        otherEntries_ = mostEntries() - entries - static_cast<uint32_t>(pieces_.size());
        otherPieces_ = tableRoom - pieces - static_cast<uint32_t>(pieces_.size());
        connect();
    }

    /* How many lent outfits nobody has released. */
    [[nodiscard]] int32_t lent() const {
        int32_t all = 0;
        for (const Lender &lender : lenders_) {
            all += lender.loads;
        }
        return all;
    }

    [[nodiscard]] std::vector<uint32_t> worn() const { return player_.ids(); }
    /* How many times somebody added the piece that the game has. */
    [[nodiscard]] int32_t usesOf(uint32_t id) const { return uses_.contains(id) ? uses_.at(id) : 0; }
    [[nodiscard]] std::vector<uint32_t> worn(const Entity &person) const {
        return others_.at(person.handle().lo).ids();
    }

    [[nodiscard]] uint32_t styleOf(uint32_t id) const {
        const auto piece = std::ranges::find(player_.pieces, id, &StyledPiece::id);
        return piece == player_.pieces.end() ? 0 : piece->style;
    }

    void (*dressed)() = nullptr; /* called each time the game dressed somebody */

    bool hasRoom = true;       /* for another draft */
    bool keepsOutfits = false; /* also those that nobody wears any more */
    bool isLoaded = true;      /* whether the game has what it needs for new outfits */
    bool canLend = true;       /* whether the outfits of others finish loading */
    uint32_t dressFrames = 0;  /* from when the game is told to dress somebody until it does */
    int32_t locks = 0;         /* that are held */
    int32_t drafts = 0;        /* that nobody has freed */
    int32_t loads = 0;         /* of the outfit of the game, that nobody has released */

  private:
    static constexpr uint32_t draftNumber = 0x00050001;
    static constexpr uint32_t noDraft = 0x0000ffff;
    static constexpr uint32_t tableRoom = 35000;
    static constexpr uint32_t colourField = 0x73186832;
    static constexpr uint32_t garmentField = 0x00dca6e6;
    static constexpr uint64_t outfitId = 0x1122334455667788;
    static constexpr uint64_t gameOutfitId = 0x2233445566778899;
    static constexpr uint64_t ownOutfitId = 0x3344556677000000;
    static constexpr size_t entityIdField = 0x9c;
    static constexpr uint32_t outfitVariant = 7;

    struct StyledPiece {
        uint32_t id;
        uint32_t style;
    };

    struct Lender {
        uint64_t model;
        uint32_t variant;
        uint32_t piece;
        int32_t loads = 0;

        /* As in the game, the lower half is the variant. */
        [[nodiscard]] uint64_t id() const { return (model << 32U) | variant; }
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
        FakePicture picture = {.texture = 0};
    };

    struct DescribedEntry {
        uint32_t id;
        uint8_t unknown1[0xc];
        const Field *fields;
        uint16_t fieldCount;
        const FakePicture *pictures;
        uint16_t pictureCount;
        uint8_t unknown2[0x6];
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

    struct Property {
        uint32_t key;
        uint32_t unknown1;
        uint32_t valueRoom;
        uint32_t valueCount;
        const uint32_t *values;
    };

    struct Way {
        uint32_t style;
        uint32_t unknown1;
        uint64_t looks[4];
        uint8_t unknown2[0x80];
        const Property *properties;
        uint16_t propertyCount;
        uint16_t propertyRoom;
    };

    struct Piece {
        uint32_t id;
        uint32_t pattern;
        uint32_t wayRoom;
        uint32_t wayCount;
        const Way *ways;
        ClothesSlot slot;
        uint8_t unknown1[0x14];
        const Property *properties;
        uint16_t propertyCount;
        uint16_t propertyRoom;
        uint8_t unknown2[0x1c];
    };

    Piece &pieceWith(uint32_t id) { return *std::ranges::find(pieces_, id, &Piece::id); }

    static constexpr uint32_t allTags = 0x2f77d9;
    static constexpr uint32_t ownKind = 0xd4a5bd74;

    Property propertyOf(uint32_t key, const std::vector<uint32_t> &values) {
        values_.push_back(values);
        const auto size = static_cast<uint32_t>(values.size());
        return {.key = key, .valueRoom = size, .valueCount = size, .values = values_.back().data()};
    }

    const Property *keep(uint32_t key, const std::vector<uint32_t> &values) {
        properties_.push_back({propertyOf(key, values)});
        return properties_.back().data();
    }

    void describe(uint32_t id, uint32_t key, const std::vector<uint32_t> &values) {
        std::vector<Property> &all = propertiesOf_[id];
        std::erase_if(all, [key](const Property &property) { return property.key == key; });
        all.push_back(propertyOf(key, values));
        pieceWith(id).properties = all.data();
        pieceWith(id).propertyCount = static_cast<uint16_t>(all.size());
        pieceWith(id).propertyRoom = pieceWith(id).propertyCount;
    }

    struct Group {
        uint8_t states[16];
        uint32_t entries[16][3];
    };

    struct Table {
        uint64_t unknown;
        uint32_t room;
        uint32_t count;
        const Piece *pieces;
        uint32_t groupCount;
        uint32_t usedEntries;
        const Group *groups;
    };

    struct Clash {
        uint32_t kind;
        uint8_t unknown1[0x10];
        uint32_t otherCount;
        const uint32_t *others;
        uint8_t unknown2[0x8];
    };

    struct ClashTable {
        const Clash *clashes;
        uint16_t count;
    };

    struct WornEntry {
        const void *info;
        const StyledPiece *choice;
        uint8_t unknown[0x18];
    };

    struct WornGroup {
        WornEntry entries[3];
    };

    struct OutfitPiece {
        uint32_t id;
        uint32_t style;
        uint8_t unknown[0x10];
    };

    struct WornOutfit {
        uint8_t unknown1[0x178];
        uint64_t id;
        uint32_t variant;
        uint32_t unknown2;
        uint32_t pieceRoom;
        uint32_t pieceCount;
        const OutfitPiece *pieces;
    };

    struct OutfitGroup {
        struct Entry {
            uint64_t key;
            const WornOutfit *outfit;
        };

        uint8_t states[16];
        Entry entries[16];
    };

    struct OutfitTable {
        uint32_t groupCount;
        const OutfitGroup *groups;
    };

    struct Look {
        uint8_t unknown[0x154];
        uint32_t outfitCount;
        const WornOutfit *const *outfits;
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

    struct Wearer {
        uint32_t number = 0;
        std::vector<StyledPiece> own;
        std::vector<StyledPiece> pieces;
        std::vector<WornGroup> groups;
        WornOutfit outfit = {};
        const WornOutfit *outfitPointer = nullptr;
        Look look = {};

        void wearOutfit(const detail::GameOutfit &worn) {
            outfit = {};
            outfit.id = worn.id;
            outfit.variant = worn.variant;
            outfitPointer = &outfit;
            look.outfitCount = 1;
            look.outfits = &outfitPointer;
        }

        void connect() {
            groups.assign((pieces.size() / 3) + 1, {});
            look.count = static_cast<uint32_t>(pieces.size());
            for (uint32_t i = 0; i < pieces.size(); i++) {
                groups[i / 3].entries[i % 3].choice = &pieces[i];
                look.groups[i / 3] = &groups[i / 3];
            }
        }

        [[nodiscard]] std::vector<uint32_t> ids() const {
            std::vector<uint32_t> ids;
            std::ranges::transform(pieces, std::back_inserter(ids), &StyledPiece::id);
            std::ranges::sort(ids);
            return ids;
        }
    };

    using UnusedOptions = detail::OutfitLoadOptions;

    static_assert(sizeof(DescribedEntry) == 0x30);
    static_assert(sizeof(Entry) == 0x68);
    static_assert(sizeof(Draft) == 0x80);
    static_assert(offsetof(Look, groups) == 0x168);
    static_assert(sizeof(Clash) == 0x28);
    static_assert(offsetof(Table, groups) == 0x20);
    static_assert(offsetof(WornOutfit, pieces) == 0x190);

    static std::vector<StyledPiece> styled(const std::vector<uint32_t> &ids) {
        std::vector<StyledPiece> pieces;
        std::ranges::transform(ids, std::back_inserter(pieces),
                               [](uint32_t id) { return StyledPiece{.id = id, .style = usualStyle}; });
        return pieces;
    }

    /* Clothes that are on their way. */
    struct Late {
        uint64_t wearer = 0;
        uint64_t outfit = 0;
        uint64_t variant = 0;
        std::vector<StyledPiece> pieces;
        uint32_t at = 0;
    };

    static Wearer &wearerOf(uint64_t handle) {
        const auto other = current_->others_.find(handle);
        return other == current_->others_.end() ? current_->player_ : other->second;
    }

    static uintptr_t lookOf(uint32_t number) {
        dressLate();
        for (const auto &[handle, wearer] : current_->others_) {
            if (wearer.number == number) {
                return reinterpret_cast<uintptr_t>(&wearer.look);
            }
        }
        return reinterpret_cast<uintptr_t>(&current_->player_.look);
    }

    static void countLoads() {
        test::put(
            addresses::outfitLoad,
            +[](const detail::GameOutfit *outfit, int32_t, void *, UnusedOptions) { countLoad(*outfit, 1); });
        test::put(addresses::outfitRelease, +[](const detail::GameOutfit *outfit) { countLoad(*outfit, -1); });
    }

    [[nodiscard]] bool isKnown(uint32_t piece) const {
        const bool isInOutfit = std::ranges::find(onlyInOutfit_, piece) != onlyInOutfit_.end();
        return isLent(piece) && (!isInOutfit || loads > 0 || player_.outfit.id == gameOutfitId);
    }

    [[nodiscard]] bool isLent(uint32_t piece) const {
        const auto lender = std::ranges::find(lenders_, piece, &Lender::piece);
        return lender == lenders_.end() || (lender->loads > 0 && canLend);
    }

    static Lender *lenderOf(uint64_t outfit) {
        const auto lender =
            std::ranges::find_if(current_->lenders_, [=](const Lender &one) { return one.id() == outfit; });
        return lender == current_->lenders_.end() ? nullptr : &*lender;
    }

    /* Another variant of the model when there is no such one. */
    static detail::GameOutfit findOutfit(uint64_t model, uint32_t variant) {
        for (const Lender &lender : current_->lenders_) {
            if (lender.model == model && lender.variant == variant) {
                return {.id = lender.id(), .variant = variant};
            }
        }
        return {.id = model << 32U, .variant = 0};
    }

    static void countLoad(const detail::GameOutfit &outfit, int32_t change) {
        Lender *const lender = lenderOf(outfit.id);
        (lender ? lender->loads : current_->loads) += change;
        current_->held_[outfit.id] += change;
        current_->unloadOutfits();
    }

    /* The game has the outfits of other models in a table while they are loaded. */
    void connectLoadedOutfits() {
        loadedOutfits_.clear();
        outfitGroups_.assign(modelOutfits_.size() + 1, {});
        for (OutfitGroup &group : outfitGroups_) {
            std::ranges::fill(group.states, 0x80);
        }
        size_t group = 0;
        for (const auto &[id, pieces] : modelOutfits_) {
            std::vector<OutfitPiece> &copies = outfitPieces_[id];
            copies.clear();
            for (const StyledPiece &piece : pieces) {
                copies.push_back({.id = piece.id, .style = piece.style});
            }
            WornOutfit &outfit = loadedOutfits_.emplace_back();
            outfit.id = id;
            outfit.pieceCount = static_cast<uint32_t>(copies.size());
            outfit.pieces = copies.data();
            outfitGroups_[group].states[3] = 1;
            constexpr uint64_t mixedIn = 0xc76f9623; /* so the key is not the id, as for most outfits of the game */
            outfitGroups_[group++].entries[3] = {.key = id ^ mixedIn, .outfit = &outfit};
        }
        outfitTable_ = {.groupCount = static_cast<uint32_t>(outfitGroups_.size()), .groups = outfitGroups_.data()};
        test::put(addresses::outfitsLoaded, &outfitTable_);
        test::put(addresses::outfitsLoadedLock, &locks);
    }

    /* With more than this, the game makes its groups anew while others look for pieces in them. */
    [[nodiscard]] uint32_t mostEntries() const { return static_cast<uint32_t>(groups_.size()) * 1392 / 100; }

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
            const uint16_t pictureCount = item.picture.texture != 0 ? 1 : 0;
            describedEntries_.push_back({.id = item.id,
                                         .fields = item.fields,
                                         .fieldCount = 2,
                                         .pictures = &item.picture,
                                         .pictureCount = pictureCount});
        }
        const void *described = describedEntries_.data();
        const auto describedCount = static_cast<uint16_t>(describedEntries_.size());
        std::memcpy(catalog_ + 0x110, &described, sizeof described);
        std::memcpy(catalog_ + 0x118, &describedCount, sizeof describedCount);

        constexpr size_t usualGroups = 64;
        groups_.assign(std::max(usualGroups, (pieces_.size() / 8) + 1), {});
        for (Group &group : groups_) {
            std::ranges::fill(group.states, 0x80);
        }
        for (uint32_t i = 0; i < pieces_.size(); i++) {
            groups_[i / 8].states[i % 8] = 1;
            groups_[i / 8].entries[i % 8][0] = pieces_[i].id;
            groups_[i / 8].entries[i % 8][1] = i;
        }
        const auto pieceCount = static_cast<uint32_t>(pieces_.size());
        table_ = {.room = tableRoom,
                  .count = pieceCount + otherPieces_,
                  .pieces = pieces_.data(),
                  .groupCount = static_cast<uint32_t>(groups_.size()),
                  .usedEntries = pieceCount + otherEntries_,
                  .groups = groups_.data()};

        clashes_.clear();
        for (const auto &[kind, others] : clashingKinds_) {
            clashes_.push_back(
                {.kind = kind, .otherCount = static_cast<uint32_t>(others.size()), .others = others.data()});
        }
        clashTable_ = {.clashes = clashes_.data(), .count = static_cast<uint16_t>(clashes_.size())};

        player_.connect();
        for (auto &[handle, wearer] : others_) {
            wearer.connect();
        }
        drafts_[1].count = static_cast<uint32_t>(draft_.size());
        drafts_[1].pieces = draft_.data();

        const void *entries = entries_.data();
        const auto count = static_cast<uint16_t>(entries_.size());
        const uint32_t number = 5;
        std::memcpy(catalog_ + 0x58, &entries, sizeof entries);
        std::memcpy(catalog_ + 0x60, &count, sizeof count);
        std::memcpy(fake::playerObject + entityIdField, &number, sizeof number);
        test::put(values::entityId, entityIdField);
        test::put(addresses::itemCatalog, &catalogPointer_);
        test::put(addresses::outfitPieces, &table_);
        test::put(addresses::outfitPieceFind, find);
        test::put(addresses::outfitPieceAdd, addPiece);
        test::put(addresses::outfitPieceLock, &locks);
        test::put(addresses::lockEnter, +[](uintptr_t lock) { ++*reinterpret_cast<int32_t *>(lock); });
        test::put(addresses::lockLeave, +[](uintptr_t lock) { --*reinterpret_cast<int32_t *>(lock); });
        connectLoadedOutfits();
        test::put(addresses::outfitClashes, &clashTable_);
        test::put(addresses::personLook, lookOf);
        test::put(addresses::outfitDrafts, drafts_);
        test::put(addresses::outfitDraftLoad, load);
        test::put(natives::outfitDraftCreate, create);
        test::put(natives::outfitDraftCopy, copy);
        test::put(natives::outfitDraftAdd, addToDraft);
        test::put(natives::outfitDraftRemove, removeFromDraft);
        test::put(
            natives::outfitDraftFree, +[](NativeContext *) {
                current_->drafts--;
                current_->unloadOutfits();
            });
        test::put(
            natives::outfitLoaded, +[](NativeContext *context) {
                const uint64_t id = context->args[0].u;
                const Lender *const lender = lenderOf(id);
                context->result[0].u = id == gameOutfitId || (id & ownOutfitId) == ownOutfitId ||
                                       (current_->isLoaded && isDraft(id) && current_->made_.contains(id)) ||
                                       (lender && lender->loads > 0 && current_->canLend) ||
                                       (current_->isLoaded && current_->modelOutfits_.contains(id));
            });
        test::put(natives::pedWear, dress);
    }

    static uintptr_t find(uintptr_t /*table*/, uint32_t id) {
        const auto piece = std::ranges::find(current_->pieces_, id, &Piece::id);
        const bool isThere = piece != current_->pieces_.end() && current_->isLent(id);
        return isThere ? reinterpret_cast<uintptr_t>(&*piece) : 0;
    }

    /* A copy with everything that the piece points to. */
    static void addPiece(uintptr_t /*table*/, const Piece *piece) {
        CHECK(current_->locks > 0);
        if (find(0, piece->id) != 0) {
            current_->uses_[piece->id]++;
            return;
        }
        CHECK(current_->table_.usedEntries < current_->mostEntries());
        CHECK(current_->table_.count < current_->table_.room);
        Piece copy = *piece;
        std::vector<Way> &ways = current_->ways_[piece->id];
        ways.assign(piece->ways, piece->ways + piece->wayCount);
        for (Way &way : ways) {
            way.properties = current_->keep(way.properties, way.propertyCount);
        }
        copy.ways = ways.data();
        copy.properties = current_->keep(piece->properties, piece->propertyCount);
        current_->pieces_.push_back(copy);
        current_->added_.insert(piece->id);
        current_->connect();
    }

    const Property *keep(const Property *properties, uint16_t size) {
        std::vector<Property> copies;
        for (uint16_t i = 0; i < size; i++) {
            copies.push_back(
                propertyOf(properties[i].key, {properties[i].values, properties[i].values + properties[i].valueCount}));
        }
        properties_.push_back(copies);
        return properties_.back().data();
    }

    static void create(NativeContext *context) {
        context->result[0].u = current_->hasRoom ? draftNumber : noDraft;
        current_->drafts += current_->hasRoom ? 1 : 0;
        current_->draft_.clear();
        current_->connect();
    }

    static void copy(NativeContext *context) {
        current_->draft_ = wearerOf(context->args[0].u).pieces;
        std::erase_if(current_->draft_, [](const StyledPiece &piece) { return !current_->isKnown(piece.id); });
        current_->connect();
        context->result[0].u = 1;
    }

    /* Another style of the same piece replaces the one before. */
    static void addToDraft(NativeContext *context) {
        const uint64_t added = context->args[1].u;
        const StyledPiece piece = {.id = static_cast<uint32_t>(added), .style = static_cast<uint32_t>(added >> 32U)};
        if (find(0, piece.id) == 0 || !current_->isKnown(piece.id)) {
            context->result[0].u = 0;
            return;
        }
        std::erase_if(current_->draft_, [piece](const StyledPiece &other) { return other.id == piece.id; });
        current_->draft_.push_back(piece);
        current_->connect();
        context->result[0].u = 1;
    }

    static void removeFromDraft(NativeContext *context) {
        const auto id = static_cast<uint32_t>(context->args[1].u);
        std::erase_if(current_->draft_, [id](const StyledPiece &piece) { return piece.id == id; });
        current_->connect();
    }

    static bool load(uint32_t draft, int32_t options, UnusedOptions /*unused*/) {
        current_->drafts_[1].id = outfitOf(current_->draft_);
        current_->make(current_->drafts_[1].id, current_->draft_);
        current_->drafts_[1].variant = outfitVariant;
        return draft == draftNumber && options == 6;
    }

    [[nodiscard]] uint32_t kindOf(const StyledPiece &worn) const {
        const auto piece = std::ranges::find(pieces_, worn.id, &Piece::id);
        const auto ways = ways_.find(piece->pattern);
        if (ways != ways_.end()) {
            for (const Way &way : ways->second) {
                if (way.style == worn.style && way.properties && way.properties->key == ownKind) {
                    return *way.properties->values;
                }
            }
        }
        return static_cast<uint32_t>(piece->slot);
    }

    [[nodiscard]] bool isClash(const StyledPiece &one, const StyledPiece &other) const {
        const auto others = clashingKinds_.find(kindOf(one));
        return others != clashingKinds_.end() &&
               std::ranges::find(others->second, kindOf(other)) != others->second.end();
    }

    /* The last piece wins, and nobody hears about it. */
    static void dropClashes(std::vector<StyledPiece> &pieces) {
        std::vector<StyledPiece> kept;
        for (auto piece = pieces.rbegin(); piece != pieces.rend(); ++piece) {
            if (std::ranges::none_of(kept,
                                     [&](const StyledPiece &other) { return current_->isClash(*piece, other); })) {
                kept.insert(kept.begin(), *piece);
            }
        }
        pieces = kept;
    }

    static void dress(NativeContext *context) {
        const uint64_t outfit = context->args[2].u;
        if (current_->dressFrames == 0 || !isDraft(outfit)) {
            dressIn(context->args[0].u, outfit, context->args[3].u, current_->draft_);
            return;
        }
        current_->late_ = {.wearer = context->args[0].u,
                           .outfit = outfit,
                           .variant = context->args[3].u,
                           .pieces = current_->draft_,
                           .at = frameNumber() + current_->dressFrames};
    }

    static void dressLate() {
        if (const Late late = current_->late_; late.outfit != 0 && frameNumber() >= late.at) {
            current_->late_ = {};
            dressIn(late.wearer, late.outfit, late.variant, late.pieces);
        }
    }

    static void dressIn(uint64_t who, uint64_t outfit, uint64_t variant, const std::vector<StyledPiece> &pieces) {
        Wearer &wearer = wearerOf(who);
        if (isDraft(outfit) && variant == outfitVariant) {
            wearer.pieces = pieces;
            dropClashes(wearer.pieces);
            std::erase_if(wearer.pieces, [](const StyledPiece &piece) {
                return std::ranges::find(current_->dropped_, piece.id) != current_->dropped_.end();
            });
        } else if (&wearer != &current_->player_ && outfit == ownOutfitId + who) {
            wearer.pieces = wearer.own;
        } else if (current_->modelOutfits_.contains(outfit)) {
            wearer.pieces = current_->modelOutfits_[outfit];
        } else {
            return;
        }
        wearer.wearOutfit({.id = outfit, .variant = outfitVariant});
        current_->unloadOutfits();
        current_->connect();
        if (current_->dressed) {
            current_->dressed();
        }
    }

    /* The same pieces are always the same outfit. */
    static uint64_t outfitOf(const std::vector<StyledPiece> &pieces) {
        uint32_t sum = 0;
        for (const StyledPiece &piece : pieces) {
            sum += (piece.id * 0x9e3779b1U) ^ piece.style;
        }
        return (outfitId >> 32U << 32U) | sum;
    }

    static bool isDraft(uint64_t outfit) { return outfit >> 32U == outfitId >> 32U; }

    /* The game makes an outfit when somebody wants it, and keeps it until nobody does. */
    void make(uint64_t outfit, const std::vector<StyledPiece> &pieces) {
        const auto [made, isNew] = made_.try_emplace(outfit);
        for (const StyledPiece &piece : pieces) {
            if (isNew) {
                made->second[piece.id] = pictureOf(piece.id, piece.style);
            }
        }
    }

    void unloadOutfits() {
        std::erase_if(made_, [this](const auto &made) {
            const auto wears = [&](const auto &other) { return other.second.outfit.id == made.first; };
            const auto held = held_.find(made.first);
            return !keepsOutfits && player_.outfit.id != made.first && late_.outfit != made.first &&
                   std::ranges::none_of(others_, wears) && (drafts == 0 || drafts_[1].id != made.first) &&
                   (held == held_.end() || held->second == 0);
        });
    }

    static inline FakeWardrobe *current_ = nullptr;

    std::map<uint64_t, std::map<uint32_t, uint64_t>> made_; /* looks by piece, for each outfit that was made */
    std::set<uint32_t> added_;
    std::map<uint32_t, int32_t> uses_;
    uint32_t otherEntries_ = 0; /* that only count */
    uint32_t otherPieces_ = 0;
    std::map<uint64_t, int32_t> held_; /* loads by outfit */
    Late late_;
    std::deque<WornOutfit> loadedOutfits_;
    std::map<uint64_t, std::vector<OutfitPiece>> outfitPieces_;
    std::vector<OutfitGroup> outfitGroups_;
    OutfitTable outfitTable_ = {};

    std::deque<Item> items_; /* sorted by id */
    std::vector<Entry> entries_;
    FakeTexts texts_;
    std::map<std::string, uint32_t> colourTexts_;
    std::deque<Described> described_; /* sorted by id */
    std::vector<DescribedEntry> describedEntries_;
    std::vector<Piece> pieces_;
    std::deque<std::vector<Property>> properties_;           /* of ways */
    std::map<uint32_t, std::vector<Property>> propertiesOf_; /* by piece */
    std::map<uint32_t, std::vector<Way>> ways_;              /* by pattern */
    std::deque<std::vector<uint32_t>> values_;               /* of all properties */
    std::map<uint32_t, std::vector<uint32_t>> clashingKinds_;
    std::vector<Clash> clashes_; /* sorted by kind */
    ClashTable clashTable_ = {};
    std::vector<Group> groups_;
    Wearer player_;
    std::map<uint64_t, Wearer> others_; /* by handle */
    std::vector<uint32_t> dropped_;
    std::vector<StyledPiece> draft_;
    Table table_ = {};
    std::vector<uint32_t> onlyInOutfit_;
    std::vector<Lender> lenders_;
    std::map<uint64_t, std::vector<StyledPiece>> modelOutfits_; /* by outfit */
    Draft drafts_[2] = {};
    alignas(8) uint8_t catalog_[0x120] = {};
    const void *catalogPointer_ = catalog_;
};

} // namespace ol::test
