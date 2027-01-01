#include "ol/disguise.hpp"

#include "core/game_lock.hpp"
#include "core/piece_table.hpp"

/*
 * Most pieces of the game say nothing themselves and take everything from their pattern. A disguised piece becomes one
 * of those: its own ways and properties are counted as none, and its pattern is a new piece that looks like the other
 * one. What it was is in a note, a piece that nothing leads to. The game keeps both for as long as its table, and so do
 * we: the game finds pieces without its lock, and removing one moves others.
 */

namespace ol {

namespace {

using detail::eachPattern;
using detail::eachProperty;
using detail::eachWay;
using detail::GameLock;
using detail::infoOf;
using detail::pieceAt;
using detail::PieceInfo;
using detail::PieceProperty;
using detail::PieceTable;
using detail::PieceWay;

constexpr int32_t mostWays = 64;
constexpr int32_t mostProperties = 32;
constexpr uint32_t staysInTable = 0xa752f342; /* the game does not count who uses the piece */
constexpr uint32_t yes = 0xb2f35c25;
constexpr uint32_t whoCanWearIt[] = {0x3a57a0fc, 0xfa177698};

/* FNV-1a */
class Hash {
  public:
    void add(uint64_t value) {
        constexpr uint32_t prime = 0x01000193;
        for (uint32_t i = 0; i < sizeof value; i++) {
            value_ = (value_ ^ static_cast<uint8_t>(value >> (i * 8U))) * prime;
        }
    }

    [[nodiscard]] uint32_t value() const { return value_; }

  private:
    uint32_t value_ = 0x811c9dc5;
};

/* Sorted by key, as the game looks them up. */
template <int32_t most> class Properties {
  public:
    void clear() { count_ = 0; }

    [[nodiscard]] bool has(uint32_t key) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const PieceProperty &property : all()) {
            if (property.key == key) {
                return true;
            }
        }
        return false;
    }

    /* The first one of a key stays. */
    void add(const PieceProperty &property) {
        if (count_ == most || has(property.key)) {
            return;
        }
        const List<PieceProperty> room = all_;
        int32_t place = count_;
        for (; place > 0 && room[place - 1].key > property.key; place--) {
            room[place] = room[place - 1];
        }
        room[place] = property;
        count_++;
    }

    [[nodiscard]] List<const PieceProperty> all() const { return {all_, count_}; }

  private:
    PieceProperty all_[most] = {};
    int32_t count_ = 0;
};

using WayProperties = Properties<8>;

PieceProperty propertyOf(uint32_t key, List<const uint32_t> values) {
    const auto size = static_cast<uint32_t>(values.size());
    return {
        .key = key,
        .unknown1 = 0,
        .valueRoom = size,
        .valueCount = size,
        .values = reinterpret_cast<uintptr_t>(values.begin()),
    };
}

/* A piece together with its patterns, as one piece that needs none. It points into the game's memory, so the game has
 * to copy it before it forgets them. */
class WholePiece {
  public:
    explicit WholePiece(List<const Disguise::Trait> traits) {
        wayCount_ = 0;
        for (const Disguise::Trait &trait : traits) {
            say(trait.key, trait.values);
        }
        say(staysInTable, {&yes, 1});
    }

    /* What was said first stays. */
    void say(uint32_t key, List<const uint32_t> values) {
        if (values.size() > 0) {
            properties_.add(propertyOf(key, values));
        }
    }

    void addLooksOf(uint32_t piece) {
        eachPattern(piece, [this](const PieceInfo &info) {
            if (info_.id == 0) {
                info_ = info;
            }
            eachWay(info, [this](const PieceWay &way) { merge(way); });
            eachProperty(info, [this](const PieceProperty &property) { properties_.add(property); });
        });
    }

    /* Only what is to be seen of a piece. */
    void addWaysOf(uint32_t piece) {
        eachPattern(piece,
                    [this](const PieceInfo &info) { eachWay(info, [this](const PieceWay &way) { merge(way); }); });
    }

    /* For the styles that the other piece lacks, such as hair under a hat. */
    void addStylesOf(uint32_t piece, uint32_t usual) {
        const PieceWay *const shown = find(usual) || wayCount_ == 0 ? find(usual) : ways_;
        eachPattern(piece, [&](const PieceInfo &info) {
            if (info_.id == 0) {
                info_ = info;
            }
            eachWay(info, [&](const PieceWay &way) { addLike(way, shown); });
        });
    }

    static bool isEmpty() { return wayCount_ == 0; }

    /* The same look on the same piece always has the same one. */
    [[nodiscard]] uint32_t idFor(uint32_t piece) const {
        Hash hash;
        hash.add(piece);
        for (int32_t i = 0; i < wayCount_; i++) {
            const PieceWay &way = List<const PieceWay>(ways_)[i];
            hash.add(way.style);
            for (const uint64_t look : way.looks) {
                hash.add(look);
            }
            hash.add(way.layerCounts);
            hash.add(way.hides);
            hash.add(way.kind);
            add(hash, List<const WayProperties>(wayProperties_)[i].all());
        }
        add(hash, properties_.all());
        return hash.value();
    }

    [[nodiscard]] PieceInfo infoWith(uint32_t id) {
        useWayProperties();
        PieceInfo info = info_;
        info.id = id;
        info.pattern = 0;
        info.wayRoom = static_cast<uint32_t>(wayCount_);
        info.wayCount = info.wayRoom;
        info.ways = reinterpret_cast<uintptr_t>(ways_);
        info.propertyRoom = static_cast<uint16_t>(properties_.all().size());
        info.propertyCount = info.propertyRoom;
        info.properties = reinterpret_cast<uintptr_t>(properties_.all().begin());
        info.links = 0;
        info.linkCounts = 0;
        return info;
    }

  private:
    static void add(Hash &hash, List<const PieceProperty> properties) {
        for (const PieceProperty &property : properties) {
            hash.add(property.key);
            for (uint32_t i = 0; i < property.valueCount; i++) {
                hash.add(memory::read<uint32_t>(property.values + (i * sizeof(uint32_t))));
            }
        }
    }

    static int32_t placeOf(uint32_t style) {
        int32_t place = 0;
        while (place < wayCount_ && List<PieceWay>(ways_)[place].style != style) {
            place++;
        }
        return place;
    }

    static PieceWay *find(uint32_t style) {
        const int32_t place = placeOf(style);
        return place < wayCount_ ? &List<PieceWay>(ways_)[place] : nullptr;
    }

    /* The game takes what a way lacks from the same way of the pattern. */
    void merge(const PieceWay &way) {
        const int32_t place = placeOf(way.style);
        if (place == mostWays) {
            return;
        }
        PieceWay &mine = List<PieceWay>(ways_)[place];
        WayProperties &said = List<WayProperties>(wayProperties_)[place];
        if (place == wayCount_) {
            wayCount_++;
            said.clear();
            mine = way;
        } else {
            const PieceWay before = mine;
            mine = way;
            for (int32_t i = 0; i < count(mine.looks); i++) {
                if (List<const uint64_t>(before.looks)[i] != 0) {
                    List<uint64_t>(mine.looks)[i] = List<const uint64_t>(before.looks)[i];
                }
            }
            if (before.layerCounts != 0) {
                mine.layers = before.layers;
                mine.layerCounts = before.layerCounts;
            }
            mine.hides = before.hides != 0 ? before.hides : mine.hides;
            mine.kind = way.kind != 0 ? way.kind : before.kind;
        }
        eachProperty(way, [&](const PieceProperty &property) {
            if (!properties_.has(property.key)) {
                said.add(property);
            }
        });
    }

    /* A way of the disguised piece, which shows another one or nothing. */
    static void addLike(const PieceWay &way, const PieceWay *shown) {
        const int32_t place = placeOf(way.style);
        if (place < wayCount_ || place == mostWays) {
            return;
        }
        PieceWay &mine = List<PieceWay>(ways_)[place];
        WayProperties &said = List<WayProperties>(wayProperties_)[place];
        if (shown) {
            mine = *shown;
            mine.style = way.style;
            said = List<WayProperties>(wayProperties_)[static_cast<int32_t>(shown - ways_)];
        } else {
            mine = way;
            for (uint64_t &look : mine.looks) {
                look = 0;
            }
            mine.layers = 0;
            mine.layerCounts = 0;
            said.clear();
        }
        wayCount_++;
    }

    static void useWayProperties() {
        for (int32_t i = 0; i < wayCount_; i++) {
            PieceWay &way = List<PieceWay>(ways_)[i];
            const List<const PieceProperty> all = List<WayProperties>(wayProperties_)[i].all();
            way.properties = all.size() > 0 ? reinterpret_cast<uintptr_t>(all.begin()) : 0;
            way.propertyCount = static_cast<uint16_t>(all.size());
            way.propertyRoom = way.propertyCount;
        }
    }

    PieceInfo info_ = {};
    Properties<mostProperties> properties_;

    /* Too much for the stack, and only one is made at a time. */
    static inline PieceWay ways_[mostWays];
    static inline WayProperties wayProperties_[mostWays];
    static inline int32_t wayCount_;
};

/* --- The table ------------------------------------------------------------------------------- */

/* The game makes a copy with everything that it points to. */
void addToTable(const PieceInfo &info) {
    using Add = void(uintptr_t table, const PieceInfo *piece);
    addresses::outfitPieceAdd.function<Add>()(addresses::outfitPieces.get(), &info);
}

/* How many pieces are ours. The number is in a note of its own, so it is as old as the table, also when the menu is
 * loaded again. */
class AddedCount {
  public:
    [[nodiscard]] static bool isThere() { return place() != 0; }
    [[nodiscard]] static uint32_t get() { return isThere() ? memory::read<uint32_t>(place()) : 0; }

    /* For a piece of that slot, as every piece needs one. */
    static void raise(ClothesSlot slot) {
        if (isThere()) {
            memory::write<uint32_t>(place(), get() + 1);
            return;
        }
        constexpr uint32_t withThisOne = 2;
        const uint32_t values[] = {id, withThisOne};
        const PieceProperty properties[] = {propertyOf(Disguise::mark, values)};
        addToTable({
            .id = id,
            .slot = slot,
            .properties = reinterpret_cast<uintptr_t>(properties),
            .propertyCount = 1,
            .propertyRoom = 1,
        });
    }

  private:
    static constexpr uint32_t id = textKeyOf("ol_disguise_count");

    static uintptr_t place() {
        uintptr_t place = 0;
        eachProperty(infoOf(id), [&](const PieceProperty &property) {
            const bool isCount = property.key == Disguise::mark && property.valueCount == 2;
            place = isCount ? property.values + sizeof(uint32_t) : place;
        });
        return place;
    }
};

/* Whether that many pieces can be added now. The game finds pieces without its lock, so it must not have to move any of
 * them for ours. */
Disguise::Result roomFor(uint32_t pieces) {
    constexpr uint32_t mostAdded = 2000;
    constexpr uint32_t leftForTheGame = 3000;
    const auto table = memory::read<PieceTable>(addresses::outfitPieces.get());
    if (AddedCount::get() + pieces > mostAdded) {
        return Disguise::Result::UsedUp;
    }
    const bool isRoom =
        table.usedEntries + pieces <= table.mostEntries() && table.count + pieces + leftForTheGame <= table.room;
    return isRoom ? Disguise::Result::Done : Disguise::Result::NoRoomYet;
}

void add(const PieceInfo &info) {
    addToTable(info);
    AddedCount::raise(info.slot);
}

uint32_t noteOf(uint32_t piece) {
    Hash hash;
    hash.add(Disguise::mark);
    hash.add(piece);
    return hash.value();
}

void addNote(const PieceInfo &original) {
    const PieceProperty properties[] = {propertyOf(Disguise::mark, {&original.id, 1})};
    add({
        .id = noteOf(original.id),
        .pattern = original.pattern,
        .slot = original.slot,
        .properties = reinterpret_cast<uintptr_t>(properties),
        .propertyCount = 1,
        .propertyRoom = 1,
    });
}

/* As the game made it. A piece that somebody else changed in this way does not say any more what it was. */
bool isOriginal(const PieceInfo &info) {
    return info.id != 0 && info.wayCount == info.wayRoom && info.propertyCount == info.propertyRoom &&
           (info.pattern == 0 || pieceAt(info.pattern) != 0);
}

bool isHidden(const PieceInfo &info, const PieceInfo &note) {
    return info.id != 0 && note.id != 0 && info.wayCount == 0 && info.propertyCount == 0 &&
           info.pattern != note.pattern;
}

/* Others may be reading the piece, so every step has to make sense on its own. */
void hideBehind(uint32_t piece, uint32_t pattern) {
    const uintptr_t at = pieceAt(piece);
    memory::write<uint32_t>(at + offsetof(PieceInfo, pattern), pattern);
    memory::write<uint32_t>(at + offsetof(PieceInfo, wayCount), 0);
    memory::write<uint16_t>(at + offsetof(PieceInfo, propertyCount), 0);
}

void showAgain(uint32_t piece) {
    const uintptr_t at = pieceAt(piece);
    const PieceInfo info = infoOf(piece);
    const PieceInfo note = infoOf(noteOf(piece));
    if (isHidden(info, note)) {
        memory::write<uint16_t>(at + offsetof(PieceInfo, propertyCount), info.propertyRoom);
        memory::write<uint32_t>(at + offsetof(PieceInfo, wayCount), info.wayRoom);
        memory::write<uint32_t>(at + offsetof(PieceInfo, pattern), note.pattern);
    }
}

/* For a piece that shows what it is, and a disguise that was made for it. */
void showAs(uint32_t piece, uint32_t disguise) {
    if (isOriginal(infoOf(piece)) && detail::disguisedPiece(infoOf(disguise)) == piece) {
        hideBehind(piece, disguise);
    }
}

/* For a piece that shows what it is. */
Disguise::Result disguise(const ClothesPiece &piece, const ClothesPiece &as, List<const Disguise::Trait> traits,
                          const ClothesPiece &with) {
    const PieceInfo original = infoOf(piece.id);
    if (!isOriginal(original)) {
        return Disguise::Result::NotPossible;
    }
    uint32_t wearers[count(whoCanWearIt)][16];
    WholePiece whole(traits);
    whole.say(Disguise::mark, {&piece.id, 1});
    for (int32_t i = 0; i < count(whoCanWearIt); i++) {
        const uint32_t key = List<const uint32_t>(whoCanWearIt)[i];
        whole.say(key, traitOf(piece, key, wearers[i]));
    }
    whole.addLooksOf(as.id);
    whole.addWaysOf(with.id);
    whole.addStylesOf(piece.id, as.style);
    if (WholePiece::isEmpty()) {
        return Disguise::Result::NotPossible;
    }
    const uint32_t id = whole.idFor(piece.id);
    const bool isNew = pieceAt(id) == 0;
    const bool isFirst = pieceAt(noteOf(piece.id)) == 0;
    if (isNew || isFirst) {
        const uint32_t needed = (isNew ? 1U : 0U) + (isFirst ? 1U : 0U) + (AddedCount::isThere() ? 0U : 1U);
        if (const Disguise::Result room = roomFor(needed); room != Disguise::Result::Done) {
            return room;
        }
    }
    if (isNew) {
        add(whole.infoWith(id));
    }
    if (isFirst) {
        addNote(original);
    }
    if (pieceAt(id) == 0 || pieceAt(noteOf(piece.id)) == 0) {
        return Disguise::Result::NotPossible;
    }
    hideBehind(piece.id, id);
    return Disguise::Result::Done;
}

} // namespace

Disguise::Result Disguise::put(const ClothesPiece &piece, const ClothesPiece &as, List<const Trait> traits,
                               const ClothesPiece &with) {
    if (!areKnown(ol::needs<Disguise::needs>)) {
        return Result::NotPossible;
    }
    const GameLock lock(addresses::outfitPieceLock);
    const uint32_t before = of(piece.id);
    showAgain(piece.id);
    const Result result = disguise(piece, as, traits, with);
    if (result != Result::Done) {
        showAs(piece.id, before);
    }
    return result;
}

uint32_t Disguise::of(uint32_t piece) {
    const PieceInfo info = infoOf(piece);
    return isHidden(info, infoOf(noteOf(piece))) ? info.pattern : 0;
}

void Disguise::putBack(uint32_t piece, uint32_t disguise) {
    if (areKnown(ol::needs<Disguise::needs>)) {
        const GameLock lock(addresses::outfitPieceLock);
        showAgain(piece);
        showAs(piece, disguise);
    }
}

void Disguise::remove(uint32_t piece) {
    if (areKnown(ol::needs<Disguise::needs>)) {
        const GameLock lock(addresses::outfitPieceLock);
        showAgain(piece);
    }
}

void Disguise::removeAll() {
    if (!areKnown(ol::needs<Disguise::needs>)) {
        return;
    }
    const GameLock lock(addresses::outfitPieceLock);
    detail::visitAllPieces([](const PieceInfo &info) {
        if (info.wayRoom == 0 && info.propertyCount == 1) {
            showAgain(detail::disguisedPiece(info));
        }
    });
}

ClothesPiece rootOf(const ClothesPiece &piece) {
    ClothesPiece root = piece;
    eachPattern(piece.id, [&](const PieceInfo &info) { root.id = info.id != 0 ? info.id : root.id; });
    return root;
}

List<uint32_t> traitOf(const ClothesPiece &piece, uint32_t key, List<uint32_t> room) {
    int32_t size = 0;
    const auto addValues = [&](const PieceProperty &property) {
        for (uint32_t i = 0; property.key == key && property.values != 0 && i < property.valueCount; i++) {
            if (size < room.size()) {
                room[size++] = memory::read<uint32_t>(property.values + (i * sizeof(uint32_t)));
            }
        }
    };
    eachPattern(piece.id, [&](const PieceInfo &info) {
        eachWay(info, [&](const PieceWay &way) {
            if (way.style == piece.style) {
                eachProperty(way, addValues);
            }
        });
        eachProperty(info, addValues);
    });
    return {room.begin(), size};
}

} // namespace ol
