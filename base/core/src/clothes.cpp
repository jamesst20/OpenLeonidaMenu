#include "ol/clothes.hpp"
#include "core/outfit_abi.hpp"

#include "core/item_catalog.hpp"
#include "core/item_text.hpp"
#include "core/spawn.hpp"
#include "ol/game.hpp"
#include "ol/game_text.hpp"
#include "ol/outfit.hpp"
#include "ol/person.hpp"

namespace ol {

namespace {

constexpr uint32_t waitFrames = 300;
constexpr uint32_t usualStyle = 0x44e21c90;
constexpr uint32_t forMen = 0xba83522e; /* tags of items */
constexpr uint32_t forWomen = 0x207ec4af;

/* --- All pieces of the game ------------------------------------------------------------------------ */

/* The game's table of them, by id. */
struct PieceTable {
    uint8_t unknown[0x10];
    uintptr_t pieces;
    uint32_t groupCount;
    uint32_t unknown2;
    uintptr_t groups;
};

/* Says where up to 16 pieces are in the table. */
struct PieceGroup {
    struct Entry {
        uint32_t id;
        uint32_t index;
        uint32_t unknown;
    };

    uint8_t states[16];
    Entry entries[16];
};

struct PieceInfo {
    uint32_t id;
    uint8_t unknown1[0x14];
    ClothesSlot slot;
    uint8_t unknown2[0x3c];
};

static_assert(offsetof(PieceTable, groups) == 0x20, "the table of clothes must match the game");
static_assert(sizeof(PieceGroup) == 0xd0, "the table of clothes must match the game");
static_assert(sizeof(PieceInfo) == 0x58, "the table of clothes must match the game");

ClothesSlot slotOf(uint32_t piece) {
    auto *const find = addresses::outfitPieceFind.function<uintptr_t(uintptr_t table, uint32_t id)>();
    const uintptr_t info = find ? find(addresses::outfitPieces.get(), piece) : 0;
    return info ? memory::read<PieceInfo>(info).slot : ClothesSlot::None;
}

template <typename Visit> void visitAllPieces(Visit visit) {
    constexpr uint8_t isFree = 0x80;
    const auto table = memory::read<PieceTable>(addresses::outfitPieces.get());
    for (uint32_t i = 0; table.groups != 0 && i < table.groupCount; i++) {
        const auto group = memory::read<PieceGroup>(table.groups + (i * sizeof(PieceGroup)));
        for (int32_t place = 0; place < count(group.states); place++) {
            if ((group.states[place] & isFree) == 0) {
                visit(memory::read<PieceInfo>(table.pieces + (group.entries[place].index * sizeof(PieceInfo))));
            }
        }
    }
}

bool isWearable(const CatalogItem &item) {
    return item.group == ItemGroup::Garment || item.group == ItemGroup::Body;
}

MadeFor madeForOf(const CatalogItem &item) {
    MadeFor madeFor = MadeFor::Anyone;
    visitTags(item, [&](uint32_t tag) {
        if (tag == forMen) {
            madeFor = MadeFor::Men;
        } else if (tag == forWomen) {
            madeFor = MadeFor::Women;
        }
    });
    return madeFor;
}

/* --- Tattoos ---------------------------------------------------------------------------------------- */

constexpr uint32_t tattoo = 0x81da4472; /* a kind of item */

struct TattooSlot {
    uint32_t slot;
    TattooArea area;
};

constexpr TattooSlot tattooSlots[] = {
    {.slot = textKeyOf("tattoofacebrowlt"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearltbck"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearltlwr"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearrtfrt"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofaceearrtlwr"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattoofacetemplert"), .area = TattooArea::Head},
    {.slot = textKeyOf("tattooneckbck"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattooneckctr"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattoonecklt"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattooneckrt"), .area = TattooArea::Neck},
    {.slot = textKeyOf("tattoochestctr"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoochestfull"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoochestlt"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoochestrt"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattootorsoctr"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattootorsofrt"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattootorsort"), .area = TattooArea::Chest},
    {.slot = textKeyOf("tattoostomach"), .area = TattooArea::Stomach},
    {.slot = textKeyOf("tattoostomachctr"), .area = TattooArea::Stomach},
    {.slot = textKeyOf("tattoobackctr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackfull"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobacklwr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobacklwrctr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackmid"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackupr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackuprctr"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackuprlt"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattoobackuprrt"), .area = TattooArea::Back},
    {.slot = textKeyOf("tattooarmelbowltbck"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmlwrltbck"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmlwrltinn"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmlwrltout"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmshoulderlt"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmsleevelt"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmuprltbck"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmuprltfrt"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmuprltout"), .area = TattooArea::LeftArm},
    {.slot = textKeyOf("tattooarmelbowrtbck"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrt"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrtbck"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrtinn"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmlwrrtout"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmshoulderrt"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmsleevert"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmuprrtbck"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmuprrtinn"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattooarmuprrtout"), .area = TattooArea::RightArm},
    {.slot = textKeyOf("tattoohandfingerslt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandfingersrt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandlt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandrt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoohandthumbrt"), .area = TattooArea::Hands},
    {.slot = textKeyOf("tattoolegkneelt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrlt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrltbck"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrltfrt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleglwrltout"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattoolegsleevelt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleguprltbck"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleguprltfrt"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattooleguprltout"), .area = TattooArea::LeftLeg},
    {.slot = textKeyOf("tattoolegkneert"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegkneertbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegkneertlt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrtbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrtinn"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleglwrrtout"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegsleevert"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattoolegsleevertlt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtfrt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtlt"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtltbck"), .area = TattooArea::RightLeg},
    {.slot = textKeyOf("tattooleguprrtout"), .area = TattooArea::RightLeg},
};

TattooArea tattooAreaOf(const CatalogItem &item, ClothesSlot slot) {
    if (item.group != ItemGroup::Body || memory::read<uint32_t>(item.type) != tattoo) {
        return TattooArea::None;
    }
    for (const TattooSlot &known : tattooSlots) {
        if (known.slot == static_cast<uint32_t>(slot)) {
            return known.area;
        }
    }
    return TattooArea::Other;
}

/* --- What a person wears --------------------------------------------------------------------------- */

struct Look {
    uint8_t unknown[0x160];
    uint32_t count;
    uint32_t unknown2;
    uintptr_t groups[64]; /* of three pieces each */
};

static_assert(offsetof(Look, groups) == 0x168, "what people wear must match the game");

struct WornPiece {
    uintptr_t info;
    uintptr_t choice;
    uint8_t unknown[0x18];
};

static_assert(sizeof(WornPiece) == 0x28, "what people wear must match the game");

struct StyledPiece {
    uint32_t id;
    uint32_t style;
};

/* Calls `visit` for each piece until it returns true. */
template <typename Visit> void visitWorn(const Entity &wearer, Visit visit) {
    constexpr uint32_t inGroup = 3;
    auto *const lookOf = addresses::personLook.function<uintptr_t(uint32_t)>();
    const uintptr_t object = wearer.object();
    const uintptr_t look = object && lookOf ? lookOf(memory::read<uint32_t>(object + values::entityId.get())) : 0;
    const uint32_t count = look ? memory::read<uint32_t>(look + offsetof(Look, count)) : 0;
    for (uint32_t i = 0; i < count && i < mostClothesOnPerson; i++) {
        const uintptr_t group =
            memory::readPointer(look + offsetof(Look, groups) + ((i / inGroup) * sizeof(uintptr_t)));
        const auto worn = memory::read<WornPiece>(group + ((i % inGroup) * sizeof(WornPiece)));
        if (group != 0 && worn.choice != 0 && visit(memory::read<StyledPiece>(worn.choice))) {
            return;
        }
    }
}

ClothesPiece wornPieceOf(const StyledPiece &worn, ClothesSlot slot) {
    return {.id = worn.id, .slot = slot, .style = worn.style, .madeFor = madeForOf(ItemCatalog().find(worn.id))};
}

/* --- Changes ---------------------------------------------------------------------------------------- */

/* An outfit that scripts fill piece by piece. The game has room for some of these. */
struct Draft {
    uint64_t id;
    uint32_t variant;
    uint8_t unknown1[0x40];
    uint32_t count;
    uintptr_t pieces;
    uint8_t unknown2[0x28];
};

static_assert(offsetof(Draft, count) == 0x4c, "outfit drafts must match the game");
static_assert(sizeof(Draft) == 0x80, "outfit drafts must match the game");

using UnusedOptions = detail::OutfitLoadOptions;

constexpr ClothesSlot tops[] = {
    ClothesSlot::TShirts, ClothesSlot::TankTops,    ClothesSlot::CropTops, ClothesSlot::Corsets,
    ClothesSlot::Shirts,  ClothesSlot::Sweatshirts, ClothesSlot::Hoodies,
};
constexpr ClothesSlot bottoms[] = {
    ClothesSlot::Trousers,
    ClothesSlot::Shorts,
    ClothesSlot::Skirts,
    ClothesSlot::BaseBottoms,
};
constexpr ClothesSlot notUnderJackets[] = {
    ClothesSlot::Shirts,
    ClothesSlot::Sweatshirts,
    ClothesSlot::Hoodies,
};
constexpr ClothesSlot inOnePiece[] = {
    ClothesSlot::Dresses,
    ClothesSlot::Overalls,
    ClothesSlot::Swimsuits,
    ClothesSlot::Costumes,
};

bool contains(List<const ClothesSlot> slots, ClothesSlot wanted) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesSlot slot : slots) {
        if (slot == wanted) {
            return true;
        }
    }
    return false;
}

/* Changes the clothes of one person at a time. */
class Tailor {
  public:
    bool start(const Entity &wearer, List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff) {
        if (isBusy_ || !wearer || !areKnown(needs<Clothes::needs>)) {
            return false;
        }
        draft_ = natives::outfitDraftCreate.call<uint32_t>(0, 0);
        if ((draft_ & noDraft) == noDraft) {
            return false;
        }
        wearer_ = Person(wearer.handle());
        started_ = frameNumber();
        isBusy_ = natives::outfitDraftCopy.call<bool>(wearer_, draft_) && fill(putOn, takeOff) && load();
        if (!isBusy_) {
            free();
        }
        return isBusy_;
    }

    [[nodiscard]] bool isBusy() const { return isBusy_; }

    void update() {
        if (!isBusy_) {
            return;
        }
        const bool isLoaded = outfit_.isLoaded();
        if (isLoaded && wearer_) {
            wearer_.wear(outfit_);
        }
        if (isLoaded || frameNumber() - started_ > waitFrames) {
            free();
        }
    }

    void reset() { isBusy_ = false; }

  private:
    static constexpr uint32_t noDraft = 0xffff;

    [[nodiscard]] uintptr_t address() const {
        return addresses::outfitDrafts.get() + ((draft_ & noDraft) * sizeof(Draft));
    }

    [[nodiscard]] uint32_t pieceIn(ClothesSlot slot) const {
        const auto draft = memory::read<Draft>(address());
        for (uint32_t i = 0; i < draft.count; i++) {
            const auto piece = memory::read<StyledPiece>(draft.pieces + (i * sizeof(StyledPiece)));
            if (slotOf(piece.id) == slot) {
                return piece.id;
            }
        }
        return 0;
    }

    [[nodiscard]] bool hasAny(List<const ClothesSlot> slots) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const ClothesSlot slot : slots) {
            if (pieceIn(slot) != 0) {
                return true;
            }
        }
        return false;
    }

    void removeFrom(ClothesSlot slot) const {
        if (const uint32_t piece = pieceIn(slot)) {
            natives::outfitDraftRemove.call(draft_, piece);
        }
    }

    /* The game replaces most of what does not go together, but only when it puts the outfit on. */
    void removeRivalsOf(ClothesSlot slot) const {
        removeFrom(slot);
        if (slot == ClothesSlot::Jackets) {
            removeAll(notUnderJackets);
        } else if (contains(notUnderJackets, slot)) {
            removeFrom(ClothesSlot::Jackets);
        }
        if (contains(tops, slot) || contains(bottoms, slot)) {
            removeAll(inOnePiece);
        } else if (contains(inOnePiece, slot)) {
            removeAll(inOnePiece);
            removeAll(tops);
            removeAll(bottoms);
        }
    }

    void removeAll(List<const ClothesSlot> slots) const {
        for (const ClothesSlot slot : slots) {
            removeFrom(slot);
        }
    }

    bool add(const ClothesPiece &piece) const {
        const uint32_t style = piece.style != 0 ? piece.style : usualStyle;
        return natives::outfitDraftAdd.call<bool>(draft_, piece.id | (uint64_t{style} << 32U));
    }

    /* Adds something simple from the shops. */
    bool addAnyFrom(ClothesSlot slot, MadeFor madeFor) const {
        const ItemCatalog catalog;
        for (uint32_t i = 0; i < catalog.size(); i++) {
            const CatalogItem item = catalog.at(i);
            if (item.group == ItemGroup::Garment && madeForOf(item) == madeFor && slotOf(item.id) == slot) {
                return add({.id = item.id, .slot = slot});
            }
        }
        return false;
    }

    /* Nobody goes out without the clothes that they need. */
    [[nodiscard]] bool dress(MadeFor madeFor) const {
        if (madeFor == MadeFor::Anyone || hasAny(inOnePiece)) {
            return true;
        }
        const bool isAlwaysCovered = madeFor == MadeFor::Women || pieceIn(ClothesSlot::Jackets) != 0;
        const bool needsTop = isAlwaysCovered && !hasAny(tops);
        const bool needsBottom = !hasAny(bottoms);
        return (!needsTop || addAnyFrom(ClothesSlot::TShirts, madeFor)) &&
               (!needsBottom || addAnyFrom(ClothesSlot::Trousers, madeFor));
    }

    [[nodiscard]] bool fill(List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff) const {
        for (const ClothesSlot slot : takeOff) {
            removeFrom(slot);
        }
        for (const ClothesPiece &piece : putOn) {
            removeRivalsOf(piece.slot);
            if (!add(piece)) {
                return false;
            }
        }
        return dress(wearer_.clothes().madeFor());
    }

    [[nodiscard]] bool load() {
        constexpr int32_t options = 6;
        auto *const load = addresses::outfitDraftLoad.function<bool(uint32_t, int32_t, UnusedOptions)>();
        if (!load(draft_, options, {})) {
            return false;
        }
        const auto draft = memory::read<Draft>(address());
        outfit_ = {.id = draft.id, .variant = draft.variant};
        return true;
    }

    void free() {
        natives::outfitDraftFree.call(draft_);
        isBusy_ = false;
    }

    bool isBusy_ = false;
    uint32_t draft_ = 0;
    uint32_t started_ = 0;
    Person wearer_;
    Outfit outfit_;
};

Tailor tailor;

} // namespace

const char *nameOf(const ClothesPiece &piece) {
    const bool isGarment = ItemCatalog().find(piece.id).group == ItemGroup::Garment;
    return gameText(itemTextKey(piece.id, isGarment ? ItemText::Finish : ItemText::Name));
}

const char *colourOf(const ClothesPiece &piece) {
    const bool isGarment = ItemCatalog().find(piece.id).group == ItemGroup::Garment;
    return gameText(itemTextKey(piece.id, isGarment ? ItemText::Name : ItemText::Finish));
}

List<ClothesPiece> clothesFor(ClothesSlot slot, MadeFor wearer, List<ClothesPiece> room) {
    const ItemCatalog catalog;
    int32_t used = 0;
    for (uint32_t i = 0; i < catalog.size() && used < room.size(); i++) {
        const CatalogItem item = catalog.at(i);
        if (!isWearable(item) || slotOf(item.id) != slot) {
            continue;
        }
        const MadeFor madeFor = madeForOf(item);
        if (madeFor == wearer || madeFor == MadeFor::Anyone || wearer == MadeFor::Anyone) {
            room[used++] = {.id = item.id, .slot = slot, .madeFor = madeFor};
        }
    }
    if (used == 0) {
        visitAllPieces([&](const PieceInfo &piece) {
            if (piece.slot == slot && used < room.size()) {
                room[used++] = {.id = piece.id, .slot = slot};
            }
        });
    }
    return {room.begin(), used};
}

List<ClothesPiece> tattoosFor(TattooArea area, List<ClothesPiece> room) {
    const ItemCatalog catalog;
    int32_t used = 0;
    for (uint32_t i = 0; i < catalog.size() && used < room.size(); i++) {
        const CatalogItem item = catalog.at(i);
        const ClothesSlot slot = item.group == ItemGroup::Body ? slotOf(item.id) : ClothesSlot::None;
        if (slot != ClothesSlot::None && tattooAreaOf(item, slot) == area) {
            room[used++] = {.id = item.id, .slot = slot, .madeFor = madeForOf(item)};
        }
    }
    return {room.begin(), used};
}

ClothesPiece pieceOf(uint32_t id) {
    const ClothesSlot slot = slotOf(id);
    return slot == ClothesSlot::None ? ClothesPiece() : wornPieceOf({.id = id, .style = 0}, slot);
}

TattooArea tattooAreaOf(const ClothesPiece &piece) {
    return tattooAreaOf(ItemCatalog().find(piece.id), piece.slot);
}

ClothesPiece Clothes::pieceIn(ClothesSlot slot) const {
    ClothesPiece found;
    visitWorn(wearer_, [&](const StyledPiece &worn) {
        if (slotOf(worn.id) == slot) {
            found = wornPieceOf(worn, slot);
        }
        return static_cast<bool>(found);
    });
    return found;
}

List<ClothesPiece> Clothes::pieces(List<ClothesPiece> room) const {
    int32_t used = 0;
    visitWorn(wearer_, [&](const StyledPiece &worn) {
        if (used < room.size()) {
            room[used++] = wornPieceOf(worn, slotOf(worn.id));
        }
        return used == room.size();
    });
    return {room.begin(), used};
}

MadeFor Clothes::madeFor() const {
    MadeFor result = MadeFor::Anyone;
    visitWorn(wearer_, [&](const StyledPiece &worn) {
        result = madeForOf(ItemCatalog().find(worn.id));
        return result != MadeFor::Anyone;
    });
    return result;
}

bool Clothes::change(List<const ClothesPiece> putOn, List<const ClothesSlot> takeOff) const {
    return tailor.start(wearer_, putOn, takeOff);
}

bool Clothes::isChanging() {
    return tailor.isBusy();
}

void updateClothes() {
    tailor.update();
}

void resetClothes() {
    tailor.reset();
}

} // namespace ol
