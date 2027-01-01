#include "common/door_abi.hpp"
#include "world/this_safe.hpp"
#include "world/world.hpp"

#include "common/fixed_list.hpp"

using namespace ol;

namespace {

/* --- Doors ----------------------------------------------------------------------------------- */

bool masterKey;

using DoorId = uint64_t;

/* What a script wants from a door. The game has more of these for one door, and the most important one decides. */
struct DoorWish {
    uint32_t decides = 0; /* bits: 1 for whether it is locked */
    uint32_t answers = 0;

    [[nodiscard]] bool decidesLock() const { return (decides & 1U) != 0; }
    [[nodiscard]] bool isLocked() const { return (answers & 1U) != 0; }
};

void setWish(DoorId door, bool decides, bool isLocked) {
    constexpr bool isImportant = true; /* the other kind loses against the locks of missions */
    menu::natives::doorSetLocked.call(door, isImportant, decides, isLocked, !decides);
}

class UnlockedDoor {
  public:
    UnlockedDoor() = default;
    explicit UnlockedDoor(DoorId id) : id_(id) {
        auto *const find = menu::addresses::doorFind.function<uintptr_t(DoorId door)>();
        const uintptr_t door = find ? find(id) : 0;
        before_ = door != 0 ? memory::read<DoorWish>(door + menu::values::doorWish.get()) : DoorWish{};
    }

    [[nodiscard]] DoorId id() const { return id_; }

    void open() const { setWish(id_, true, false); }
    void giveBack() const { setWish(id_, before_.decidesLock(), before_.isLocked()); }

  private:
    DoorId id_ = 0;
    DoorWish before_;
};

FixedList<UnlockedDoor, 64> unlockedDoors;

bool isUnlocked(DoorId id) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const UnlockedDoor &door : unlockedDoors) {
        if (door.id() == id) {
            return true;
        }
    }
    return false;
}

using menu::abi::MapName;

/* The game's own function for this makes a door of whatever it is asked about, and crashes for an object that is not
 * from the map. This one only looks. */
DoorId doorIdOf(uintptr_t object) {
    auto *const nameOf = menu::addresses::objectMapName.function<MapName(uintptr_t object)>();
    auto *const numberOf = menu::addresses::doorNumber.function<DoorId(const MapName *name)>();
    if (!nameOf || !numberOf || object == 0) {
        return 0;
    }
    const MapName name = nameOf(object);
    return numberOf(&name);
}

void unlock(uintptr_t object) {
    const DoorId id = doorIdOf(object);
    if (id == 0 || !menu::natives::doorLocked.call<bool>(id)) {
        return;
    }
    if (isUnlocked(id)) {
        setWish(id, true, false); /* a mission locked it again */
        return;
    }
    if (unlockedDoors.isFull()) {
        unlockedDoors[0].giveBack();
        unlockedDoors.remove(0);
    }
    const UnlockedDoor door(id);
    unlockedDoors.add(door);
    door.open();
}

void updateDoors() {
    constexpr uint32_t frames = 20;
    constexpr float reach = 6.0F; /* metres */
    if (masterKey) {
        if (frameNumber() % frames == 0) {
            eachObjectNear(EntityKind::Object, reach, unlock);
        }
        return;
    }
    for (const UnlockedDoor &door : unlockedDoors) {
        door.giveBack();
    }
    unlockedDoors.clear();
}

/* --- Safes ----------------------------------------------------------------------------------- */

/* The game's table of the codes: groups of 16 places. */
struct SafeGroup {
    static constexpr int32_t places = 16;

    struct Code {
        uint32_t name;
        uint8_t unknown[0x84];
    };

    int8_t used[places]; /* negative for a free place */
    Code codes[places];
};

static_assert(sizeof(SafeGroup) == 0x890, "a group must match the game");

/* The start of the game's pool for the parts of texts that scripts make. */
struct TextPool {
    uint8_t unknown[0xc];
    uint32_t places;
    uint32_t used;
};

/* The scripts of the game hear of each new code. After many at once this pool was full, and then the game stops itself,
 * so most of it stays free. */
bool hasRoomForTexts() {
    const uintptr_t pool = memory::readPointer(menu::addresses::scriptTexts.get());
    if (pool == 0) {
        return false;
    }
    const auto texts = memory::read<TextPool>(pool);
    return texts.used < texts.places / 4;
}

bool alwaysKnowCodes;

/* Tells both characters all codes, one at a time. */
class SafeCodes {
  public:
    void askToStart() {
        if (!isAsked_) {
            ask("Learn all safe codes?", "It is saved with your game and can't be undone.", [this] { start(); });
        }
    }

    void update() {
        if (!isAsked_ && !alwaysKnowCodes) {
            next_ = 0;
            framesToWait_ = 0;
            return;
        }
        if (framesToWait_ > 0) {
            framesToWait_--;
            return;
        }
        constexpr uint32_t framesPerCode = 4; /* the texts for a code come a little later */
        if (frameNumber() % framesPerCode != 0 || !hasRoomForTexts()) {
            return;
        }
        constexpr int32_t placesAtOnce = 4;
        constexpr uint32_t mostGroups = 0x1000;
        const uintptr_t table = menu::addresses::safeCodes.get();
        const auto groups = memory::read<uint32_t>(table);
        const uintptr_t first = memory::readPointer(table + 8);
        const int32_t places =
            first != 0 && groups <= mostGroups ? static_cast<int32_t>(groups) * SafeGroup::places : 0;
        for (int32_t i = 0; i < placesAtOnce && next_ < places * characters; i++) {
            const bool isPlayer = next_ < places;
            const Handle person = isPlayer ? Player::current().handle() : partner();
            const int32_t place = isPlayer ? next_ : next_ - places;
            const Result result = person ? learn(first, place, person) : Result::Refused;
            next_++;
            if (result == Result::Refused) { /* so are the others, until later */
                hasRefused_ = hasRefused_ || isPlayer;
                next_ = isPlayer ? places : places * characters;
            }
            if (result != Result::Nothing) {
                break;
            }
        }
        if (next_ >= places * characters) {
            finish();
        }
    }

  private:
    static constexpr int32_t characters = 2; /* the one that is played comes first */

    enum class Result : uint8_t { Nothing, Learned, Refused };

    /* Empty while the story has only one of them. */
    static Handle partner() { return menu::natives::partnerPed.call<Handle>(); }

    void start() {
        isAsked_ = true;
        next_ = 0;
        framesToWait_ = 0;
        learned_ = 0;
        hasRefused_ = false;
    }

    void finish() {
        constexpr int32_t framesBetween = 300; /* codes change only now and then */
        if (isAsked_ && hasRefused_ && learned_ == 0) {
            showProblem("You cannot learn the codes now.");
        } else if (isAsked_) {
            showHelp(learned_ > 0 ? "You know all safe codes now." : "There is no safe code left to learn.");
        }
        isAsked_ = false;
        next_ = 0;
        framesToWait_ = framesBetween;
    }

    Result learn(uintptr_t first, int32_t place, const Handle &person) {
        const uintptr_t group = first + (static_cast<uintptr_t>(place / SafeGroup::places) * sizeof(SafeGroup));
        const int32_t index = place % SafeGroup::places;
        if (memory::read<int8_t>(group + index) < 0) {
            return Result::Nothing;
        }
        const auto code = memory::read<SafeCode>(group + offsetof(SafeGroup, codes) +
                                                 (static_cast<uintptr_t>(index) * sizeof(SafeGroup::Code)));
        if (code == 0 || knowsSafeCode(code, person)) {
            return Result::Nothing;
        }
        if (!teachSafeCode(code, person)) {
            return Result::Refused;
        }
        learned_++;
        return Result::Learned;
    }

    bool isAsked_ = false; /* for once, by the player */
    bool hasRefused_ = false;
    int32_t next_ = 0;
    int32_t framesToWait_ = 0;
    int32_t learned_ = 0;
};

SafeCodes safeCodes;

void askToAlwaysKnowCodes() {
    if (!alwaysKnowCodes) {
        return;
    }
    alwaysKnowCodes = false; /* until the player says yes */
    ask("Always know all codes?", "They are saved with your game, and stay there after you switch this off.",
        [] { alwaysKnowCodes = true; });
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"master_key", masterKey, false},
    {"always_know_codes", alwaysKnowCodes, false},
};

constexpr Item masterKeyItems[] = {
    Toggle("Master key", masterKey)
        .needs(
            needs<nearbyNeeds, menu::natives::doorLocked, menu::natives::doorSetLocked, menu::addresses::objectMapName,
                  menu::addresses::doorNumber, menu::addresses::doorFind, menu::values::doorWish>)
        .about("Unlocks the doors of buildings within 6 m; switching it off locks them again"),
};

constexpr auto allCodesNeeds =
    needs<teachSafeCodeNeeds, menu::natives::partnerPed, menu::addresses::safeCodes, menu::addresses::scriptTexts>;

constexpr Item safeCodeItems[] = {
    Action("Learn this safe's code", learnThisSafe)
        .needs(needs<thisSafeNeeds>)
        .about("Shows the code of the safe within 3 m, and keeps it in your save"),
    Action("Learn this keypad's code", learnThisKeypad)
        .needs(needs<thisKeypadNeeds>)
        .about("Shows the code of the keypad within 3 m, and keeps it in your save if the game can"),
    Action("Learn all safe codes", [] { safeCodes.askToStart(); })
        .needs(allCodesNeeds)
        .about("Jason and Lucia know them from then on, and those of most keypads. It stays in your save"),
    Toggle("Always know all codes", alwaysKnowCodes)
        .onChange(askToAlwaysKnowCodes)
        .foundBy("safe keypad")
        .needs(allCodesNeeds)
        .about("Jason and Lucia know all codes; story keypads show theirs when near. Stays in your save"),
};

} // namespace

bool isDoor(uintptr_t object) {
    auto *const find = menu::addresses::doorFind.function<uintptr_t(DoorId door)>();
    const DoorId id = doorIdOf(object);
    return find && id != 0 && find(id) != 0;
}

const Feature locksFeature = {
    .settings = settings,
    .frame =
        [] {
            updateDoors();
            safeCodes.update();
            if (alwaysKnowCodes && areKnown(needs<storyKeypadNeeds>)) {
                showStoryKeypad();
            }
        },
};

const Rows masterKeyRows = masterKeyItems;
const Rows safeCodeRows = safeCodeItems;
