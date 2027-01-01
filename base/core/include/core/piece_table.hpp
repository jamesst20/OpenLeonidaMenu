#pragma once

#include "ol/clothes.hpp"
#include "ol/disguise.hpp"
#include "ol/memory.hpp"

/* The game's table of everything that people wear or have on their bodies. */

namespace ol::detail {

struct PieceTable {
    uint8_t unknown[0x8];
    uint32_t room; /* for pieces */
    uint32_t count;
    uintptr_t pieces;
    uint32_t groupCount;
    uint32_t usedEntries;
    uintptr_t groups;

    /* With more than this, the game makes its groups anew and frees the old ones. */
    [[nodiscard]] constexpr uint32_t mostEntries() const {
        constexpr uint32_t inGroup = 16;
        constexpr uint32_t percentUsed = 87;
        return groupCount * inGroup * percentUsed / 100;
    }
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

/* What a piece does not say itself comes from its pattern. */
struct PieceInfo {
    uint32_t id;
    uint32_t pattern; /* the piece that this one is a colour of */
    uint32_t wayRoom;
    uint32_t wayCount;
    uintptr_t ways;
    ClothesSlot slot;
    uint32_t family;
    uint8_t unknown1[0x10];
    uintptr_t properties;
    uint16_t propertyCount;
    uint16_t propertyRoom;
    uint8_t unknown2[0xc];
    uintptr_t links;
    uint32_t linkCounts;
    uint32_t unknown3;
};

/* One of the ways to wear a piece. */
struct PieceWay {
    uint32_t style;
    uint32_t kind;
    uint64_t looks[4]; /* the shape and its pictures, each by its hash */
    uint64_t unknown1;
    uintptr_t layers;
    uint32_t layerCounts;
    uint32_t unknown2;
    uint32_t hides;
    uint8_t unknown3[0x64];
    uintptr_t properties;
    uint16_t propertyCount;
    uint16_t propertyRoom;
    uint32_t unknown4;
};

/* Something the game says about a piece, such as its style. */
struct PieceProperty {
    uint32_t key;
    uint32_t unknown1;
    uint32_t valueRoom;
    uint32_t valueCount;
    uintptr_t values;
};

static_assert(offsetof(PieceTable, groups) == 0x20, "the table of clothes must match the game");
static_assert(sizeof(PieceGroup) == 0xd0, "the table of clothes must match the game");
static_assert(offsetof(PieceInfo, properties) == 0x30, "the table of clothes must match the game");
static_assert(offsetof(PieceInfo, links) == 0x48, "the table of clothes must match the game");
static_assert(sizeof(PieceInfo) == 0x58, "the table of clothes must match the game");
static_assert(offsetof(PieceWay, layers) == 0x30, "the table of clothes must match the game");
static_assert(offsetof(PieceWay, properties) == 0xa8, "the table of clothes must match the game");
static_assert(sizeof(PieceWay) == 0xb8, "the table of clothes must match the game");
static_assert(sizeof(PieceProperty) == 0x18, "the table of clothes must match the game");

/* Where the game keeps a piece until pieces are added or removed, or 0. */
inline uintptr_t pieceAt(uint32_t piece) {
    auto *const find = addresses::outfitPieceFind.function<uintptr_t(uintptr_t table, uint32_t id)>();
    return find && piece != 0 ? find(addresses::outfitPieces.get(), piece) : 0;
}

/* Empty for a piece that the game does not have. */
inline PieceInfo infoOf(uint32_t piece) {
    const uintptr_t at = pieceAt(piece);
    return at != 0 ? memory::read<PieceInfo>(at) : PieceInfo{};
}

/* The game makes a copy with everything that it points to. Of a piece that it has, it only counts one more use. Hold
 * the lock of the table for this. */
inline void addToTable(const PieceInfo &info) {
    using Add = void(uintptr_t table, const PieceInfo *piece);
    addresses::outfitPieceAdd.function<Add>()(addresses::outfitPieces.get(), &info);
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

/* A piece, the pattern that it is a colour of, the pattern of that one, and so on. */
template <typename Use> void eachPattern(uint32_t piece, const Use &use) {
    constexpr int32_t mostPatterns = 4;
    for (int32_t i = 0; piece != 0 && i < mostPatterns; i++) {
        const PieceInfo info = infoOf(piece);
        use(info);
        piece = info.pattern;
    }
}

template <typename Use> void eachWay(const PieceInfo &info, const Use &use) {
    constexpr uint32_t mostWays = 64;
    for (uint32_t i = 0; info.ways != 0 && i < info.wayCount && i < mostWays; i++) {
        use(memory::read<PieceWay>(info.ways + (i * sizeof(PieceWay))));
    }
}

/* Everything that the game says about a piece, or about one way to wear it. */
template <typename Owner, typename Use> void eachProperty(const Owner &owner, const Use &use) {
    constexpr uint32_t mostProperties = 32;
    for (uint32_t i = 0; owner.properties != 0 && i < owner.propertyCount && i < mostProperties; i++) {
        use(memory::read<PieceProperty>(owner.properties + (i * sizeof(PieceProperty))));
    }
}

inline uint32_t firstValueOf(const PieceProperty &property) {
    return property.values != 0 && property.valueCount > 0 ? memory::read<uint32_t>(property.values) : 0;
}

/* The piece that a disguise added this one for, or 0 for the game's own pieces. */
inline uint32_t disguisedPiece(const PieceInfo &info) {
    uint32_t piece = 0;
    eachProperty(info, [&](const PieceProperty &property) {
        piece = property.key == Disguise::mark ? firstValueOf(property) : piece;
    });
    return piece;
}

} // namespace ol::detail
