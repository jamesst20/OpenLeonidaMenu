#include "core/game_lock.hpp"
#include "core/person_look.hpp"
#include "ol/clothes.hpp"

namespace ol {

namespace {

/* The game's table of all outfits that are loaded. */
struct OutfitTable {
    uint32_t groupCount;
    uint32_t unknown;
    uintptr_t groups;
};

struct OutfitGroup {
    struct Entry {
        uint64_t key;     /* made of the id and more */
        uintptr_t outfit; /* see detail::WornOutfit */
    };

    uint8_t states[16];
    Entry entries[16];
};

static_assert(sizeof(OutfitGroup) == 0x110, "the table of outfits must match the game");

detail::WornOutfit loadedOutfit(const Outfit &outfit) {
    constexpr uint8_t isFree = 0x80;
    constexpr uint32_t mostGroups = 0x1000;
    const detail::GameLock lock(addresses::outfitsLoadedLock);
    const auto table = memory::read<OutfitTable>(addresses::outfitsLoaded.get());
    for (uint32_t i = 0; table.groups != 0 && i < table.groupCount && i < mostGroups; i++) {
        const auto group = memory::read<OutfitGroup>(table.groups + (i * sizeof(OutfitGroup)));
        for (int32_t place = 0; place < count(group.states); place++) {
            const uintptr_t at = List<const OutfitGroup::Entry>(group.entries)[place].outfit;
            if ((List<const uint8_t>(group.states)[place] & isFree) != 0 || at == 0) {
                continue;
            }
            const auto loaded = memory::read<detail::WornOutfit>(at);
            if (loaded.id == outfit.id && loaded.variant == outfit.variant) {
                return loaded;
            }
        }
    }
    return {};
}

} // namespace

List<ClothesPiece> piecesOf(const Outfit &outfit, List<ClothesPiece> room) {
    if (!areKnown(needs<outfitPiecesNeeds>) || !outfit || !outfit.isLoaded()) {
        return {};
    }
    const detail::WornOutfit loaded = loadedOutfit(outfit);
    int32_t used = 0;
    for (uint32_t i = 0; loaded.pieces != 0 && i < loaded.pieceCount && used < room.size(); i++) {
        const auto piece = memory::read<detail::OutfitPiece>(loaded.pieces + (i * sizeof(detail::OutfitPiece)));
        room[used] = pieceOf(piece.id);
        room[used].style = piece.style;
        used += room[used] ? 1 : 0;
    }
    return {room.begin(), used};
}

} // namespace ol
