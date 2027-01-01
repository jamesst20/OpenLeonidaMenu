#include "core/outfit_keeper.hpp"

#include "core/game_lock.hpp"
#include "core/piece_table.hpp"
#include "ol/clothes.hpp"
#include "ol/disguise.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

struct Kept {
    Person person;
    Outfit original;
    Outfit edited;
};

constexpr int32_t mostKept = 64;

Kept kept[mostKept];
int32_t oldest;

Kept *keptFor(const Person &person) {
    for (Kept &entry : kept) {
        if (entry.original && entry.person == person) {
            return &entry;
        }
    }
    return nullptr;
}

void release(Kept &entry) {
    if (entry.original) {
        entry.original.release();
    }
    entry = {};
}

/* The player keeps theirs, however many others are dressed. */
Kept &freeEntry() {
    for (Kept &entry : kept) {
        if (!entry.original) {
            return entry;
        }
    }
    const List<Kept> all = kept;
    if (all[oldest].person == Player::current()) {
        oldest = (oldest + 1) % mostKept;
    }
    Kept &entry = all[oldest];
    oldest = (oldest + 1) % mostKept;
    release(entry);
    return entry;
}

/* One use more, so the game never removes them. */
void keepPatternsOf(const ClothesPiece &piece) {
    constexpr int32_t mostPatterns = 8;
    uint32_t pattern = detail::infoOf(piece.id).pattern;
    for (int32_t i = 0; i < mostPatterns; i++) {
        const detail::PieceInfo info = detail::infoOf(pattern);
        if (info.id == 0) {
            return;
        }
        detail::addToTable(info);
        pattern = info.pattern;
    }
}

Outfit keptPatternsOf;

/* The game remembers the hat and the glasses of the player. When it forgets them, it removes one use of each of their
 * patterns. After one that nobody uses any more it goes on with a wrong piece, and crashes later. What the shops sell
 * is always in use, but what others wear is not. */
void keepPatterns() {
    static ClothesPiece room[mostClothesOnPerson];
    const Player player = Player::current();
    const Outfit worn = player.outfit();
    if (!worn || worn == keptPatternsOf || !areKnown(needs<Disguise::needs, Clothes::needs>)) {
        return;
    }
    keptPatternsOf = worn;
    const List<const ClothesPiece> garments = player.clothes().garments(room);
    const detail::GameLock lock(addresses::outfitPieceLock);
    for (const ClothesPiece &piece : garments) {
        keepPatternsOf(piece);
    }
}

} // namespace

void keepOutfitOf(const Person &person, const Outfit &edited) {
    const Outfit worn = person.outfit();
    if (Kept *const entry = keptFor(person)) {
        if (!worn || worn == entry->edited) {
            entry->edited = edited;
            return;
        }
        release(*entry); /* the game dressed them in the meantime */
    }
    if (worn) {
        worn.load();
        freeEntry() = {.person = person, .original = worn, .edited = edited};
    }
}

void releaseOutfitOf(const Person &person) {
    if (Kept *const entry = keptFor(person)) {
        release(*entry);
    }
}

Outfit keptOutfitOf(const Person &person) {
    const Kept *const entry = keptFor(person);
    return entry && entry->edited == person.outfit() ? entry->original : Outfit();
}

void updateOutfits() {
    for (Kept &entry : kept) {
        if (entry.original && !entry.person) {
            release(entry);
        }
    }
    keepPatterns();
}

/* The game has unloaded everything by itself. */
void resetOutfits() {
    for (Kept &entry : kept) {
        entry = {};
    }
    keptPatternsOf = {};
    oldest = 0;
}

} // namespace ol
