#include "check.hpp"
#include "common/door_abi.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "teleport/locations.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

using namespace ol;

namespace {

/* --- Doors ----------------------------------------------------------------------------------- */

using Objects = test::FakeEntities<3>; /* the last one is no door */

struct Door {
    bool isLocked = true; /* when no script says anything else */
    uint32_t decides = 0;
    uint32_t answers = 0;

    [[nodiscard]] bool locked() const { return (decides & 1U) != 0 ? (answers & 1U) != 0 : isLocked; }
};

constexpr uint64_t firstDoor = 0x5000;
constexpr size_t nameField = 0xa8;
Door doors[2];

Door *doorOf(uint64_t id) {
    return id >= firstDoor && id < firstDoor + std::size(doors) ? &doors[id - firstDoor] : nullptr;
}

using MapName = menu::abi::MapName;

MapName mapNameOf(uintptr_t object) {
    MapName name = {};
    std::memcpy(&name, reinterpret_cast<const void *>(object + nameField), sizeof name);
    return name;
}

uint64_t doorNumberOf(const MapName *name) {
    return name->halves[0];
}

void setLocked(NativeContext *context) {
    Door &door = *doorOf(context->args[0].u);
    CHECK_EQUAL(context->args[1].u, 1);
    if (context->args[4].u != 0) {
        door.decides = 0;
        door.answers = 0;
    } else {
        door.decides = static_cast<uint32_t>(context->args[2].u);
        door.answers = static_cast<uint32_t>(context->args[3].u);
    }
}

void openLocks() {
    test::openMenu();
    CHECK(rows::choose("World"));
}

void startWithDoors() {
    test::start();
    Objects::use(EntityKind::Object);
    std::ranges::fill(doors, Door{});
    for (int32_t slot = 0; slot < 3; slot++) {
        Objects::set(slot, 0x70, fake::playerPosition);
    }
    Objects::set(0, nameField, firstDoor);
    Objects::set(1, nameField, firstDoor + 1);
    test::put(values::entityPlace, 0x70);
    test::put(values::entityCell, 0x90);
    test::put(menu::values::doorWish, offsetof(Door, decides));
    test::put(menu::addresses::doorFind, +[](uint64_t id) { return reinterpret_cast<uintptr_t>(doorOf(id)); });
    test::put(menu::addresses::objectMapName, mapNameOf);
    test::put(menu::addresses::doorNumber, doorNumberOf);
    test::put(
        menu::natives::doorLocked,
        +[](NativeContext *context) { context->result[0].u = doorOf(context->args[0].u)->locked() ? 1 : 0; });
    test::put(menu::natives::doorSetLocked, setLocked);
    openLocks();
}

/* --- Safes ----------------------------------------------------------------------------------- */

struct Code {
    uint32_t name;
    uint8_t unknown[0x84];
};

struct Group {
    uint8_t used[16];
    Code codes[16];
};

struct Table {
    uint32_t groups;
    const Group *first;
};

Group groups[2];
const Table table = {.groups = 2, .first = groups};
std::vector<uint32_t> learned;
std::vector<uint32_t> learnedByPartner;
bool canLearn;
constexpr Handle partnerPerson = {.lo = 0x55, .hi = 0x66};
constexpr Handle partnerCharacter = {.lo = 0x99, .hi = 0xaa};
Handle partner;
Handle character; /* of the player */

struct Lesson {
    uint32_t code;
    uint64_t character;
    uint64_t isKept;
};

std::vector<Lesson> lessons;

bool isPartner(const NativeContext *context, int32_t first) {
    return context->args[first].u == partnerPerson.lo && context->args[first + 1].u == partnerPerson.hi;
}

/* The game's pool for the texts of scripts, which make two for each code that is new. */
struct TextPool {
    uint8_t unknown[0xc];
    uint32_t places;
    uint32_t used;
};

TextPool texts;
const TextPool *const textsPointer = &texts;

void teach(NativeContext *context) {
    const auto code = static_cast<uint32_t>(context->args[0].u);
    lessons.push_back({.code = code, .character = context->args[1].u, .isKept = context->args[3].u});
    texts.used += 2;
    if (canLearn) {
        (context->args[1].u == partnerCharacter.lo ? learnedByPartner : learned).push_back(code);
    }
}

void startWithSafes() {
    test::start();
    learned.clear();
    learnedByPartner.clear();
    lessons.clear();
    canLearn = true;
    partner = {};
    character = {.lo = 0x77, .hi = 0x88};
    texts = {.unknown = {}, .places = 300, .used = 1};
    std::memset(groups, 0, sizeof groups);
    for (Group &group : groups) {
        std::ranges::fill(group.used, 0x80);
    }
    test::put(menu::addresses::safeCodes, &table);
    test::put(menu::addresses::scriptTexts, &textsPointer);
    test::put(
        menu::natives::safeCodeKnown, +[](NativeContext *context) {
            const std::vector<uint32_t> &known = isPartner(context, 1) ? learnedByPartner : learned;
            context->result[0].u = std::ranges::find(known, context->args[0].u) != known.end() ? 1 : 0;
        });
    test::put(
        menu::natives::pedCharacter, +[](NativeContext *context) {
            const Handle found = isPartner(context, 0) ? partnerCharacter : character;
            context->result[0].u = found.lo;
            context->result[1].u = found.hi;
        });
    test::put(
        menu::natives::partnerPed, +[](NativeContext *context) {
            context->result[0].u = partner.lo;
            context->result[1].u = partner.hi;
        });
    test::put(menu::natives::safeCodeTeach, teach);
    openLocks();
}

/* What the native for the lock of an object writes. */
struct Lock {
    const uint8_t *kind;
    uint8_t unknown[0x10];
    uint32_t code;
    uint8_t unknown2[0xc];
};

struct Digits {
    const void *kind;
    uint32_t unknown;
    int32_t digits[8];
    int32_t count;
};

constexpr uint32_t bowlingCode = 0x333; /* 1819 */
constexpr uint32_t otherCode = 0x444;   /* 40256 */
constexpr uint32_t idField = 0x9c;
uint32_t lockCodes[3];
bool hasLock[3];

void readLock(NativeContext *context) {
    auto *const lock = reinterpret_cast<Lock *>(context->args[2].u);
    uint32_t kind = 0;
    std::memcpy(&kind, lock->kind + 0x18, sizeof kind);
    CHECK_EQUAL(kind, 0x5678d12fU);
    const uint64_t slot = context->args[0].u - Objects::firstHandle;
    lock->code = lockCodes[slot];
    context->result[0].u = 1;
}

void readDigits(NativeContext *context) {
    auto *const out = reinterpret_cast<Digits *>(context->args[1].u);
    const std::vector<int32_t> digits = context->args[0].u == bowlingCode ? std::vector<int32_t>{1, 8, 1, 9}
                                        : context->args[0].u == otherCode ? std::vector<int32_t>{4, 0, 2, 5, 6}
                                                                          : std::vector<int32_t>{};
    std::ranges::copy(digits, out->digits);
    out->count = static_cast<int32_t>(digits.size());
    context->result[0].u = digits.empty() ? 0 : 1;
}

void startNearSafes() {
    startWithSafes();
    Objects::use(EntityKind::Object);
    std::ranges::fill(lockCodes, 0U);
    std::ranges::fill(hasLock, false);
    test::put(values::entityPlace, 0x70);
    test::put(values::entityCell, 0x90);
    test::put(values::entityId, idField);
    test::put(menu::addresses::objectLockPart, +[](uint32_t id) { return uintptr_t{hasLock[id] ? 1U : 0U}; });
    test::put(menu::natives::objectLock, readLock);
    test::put(menu::natives::safeCodeDigits, readDigits);
}

/* Puts one at so many metres from the player. */
void putSafe(int32_t slot, uint32_t code, const Vec3 &step) {
    Objects::set(slot, 0x70, fake::playerPosition + step);
    Objects::set(slot, idField, static_cast<uint32_t>(slot));
    lockCodes[slot] = code;
    hasLock[slot] = true;
}

/* What the game keeps about the objects near the player that run a script. */
struct Scripted {
    const void *kind = nullptr;
    uintptr_t object = 0;
    const void *record = nullptr;
    uint64_t unknown = 0;
};

struct Record {
    const void *kind = nullptr;
    uint8_t unknown[0xb0] = {};
    uint32_t code = 0;
};

static_assert(offsetof(Record, code) == 0xb8);

const int scriptedKind = 0;
const int keypadKind = 0;
const int otherKind = 0;
Scripted scripted[5]; /* the last one is behind the end */
Record records[4];
const void *scriptLists[40];
const void *const scriptListsPointer = scriptLists;

/* What the scripts keep about keypads: a list of parts, in it the keypads, and for each of them its script. */
template <typename Item, int32_t size> struct FakeList {
    const void *kind = nullptr;
    uint32_t count = 0;
    uint32_t room = 0;
    uint32_t itemSize = sizeof(Item);
    uint32_t unknown[3] = {};
    const void *itemKind = nullptr;
    Item items[size] = {};
};

struct KeypadScript {
    uint8_t unknown[0xdc] = {};
    uint8_t handle[sizeof(Handle)] = {};
    uint8_t unknown2[4] = {};
    const void *digits = nullptr;
};

static_assert(offsetof(KeypadScript, digits) == 0xf0);

const int listKind = 0;
const int digitKind = 0;
const int servicesKind = 0;
FakeList<uint8_t, 8> scriptDigits[3];
KeypadScript keypadScripts[3];
const void *keypadItems[3][4];
FakeList<const void *, 3> keypadList;
const void *keypadsOfPart[2];
const void *keypadPart[5];
FakeList<const void *, 40> scriptParts;
const void *scriptServices[5];
uint64_t scriptTable[256];
alignas(8) uint8_t allScriptObjects[0x15b0];
const void *const allScriptObjectsPointer = allScriptObjects;

void startStoryKeypads() {
    for (int32_t i = 0; i < 3; i++) {
        scriptDigits[i] = {.kind = &listKind, .itemKind = &digitKind};
        keypadScripts[i] = {.digits = &scriptDigits[i]};
        keypadItems[i][3] = &keypadScripts[i];
    }
    keypadList = {.kind = &listKind};
    keypadsOfPart[1] = &keypadList;
    keypadPart[4] = keypadsOfPart;
    scriptParts = {.kind = &listKind, .count = 40};
    scriptParts.items[38] = keypadPart;
    scriptServices[0] = &servicesKind;
    scriptServices[4] = &scriptParts;
    std::ranges::fill(scriptTable, 0);
    scriptTable[19] = reinterpret_cast<uint64_t>(scriptServices) | (uint64_t{0x12} << 56U);
    const void *const table = scriptTable;
    std::memcpy(allScriptObjects + 0x15a8, &table, sizeof table);
    test::put(menu::addresses::scriptObjects, &allScriptObjectsPointer);
    test::put(menu::addresses::scriptServicesClass, &servicesKind);
    test::put(menu::addresses::scriptListClass, &listKind);
    test::put(menu::addresses::scriptDigitClass, &digitKind);
}

/* One that only the story opens. */
void putStoryKeypad(int32_t slot, std::initializer_list<uint8_t> digits, const Vec3 &step) {
    Objects::set(slot, 0x70, fake::playerPosition + step);
    const Handle handle = Objects::handle(slot);
    const auto place = static_cast<int32_t>(keypadList.count++);
    std::memcpy(keypadScripts[place].handle, &handle, sizeof handle);
    std::ranges::copy(digits, scriptDigits[place].items);
    scriptDigits[place].count = static_cast<uint32_t>(digits.size());
    keypadList.items[place] = keypadItems[place];
}

void startNearKeypads() {
    startNearSafes();
    startStoryKeypads();
    std::ranges::fill(scripted, Scripted{});
    std::ranges::fill(records, Record{});
    for (int32_t i = 0; i < 4; i++) {
        scripted[i].kind = &scriptedKind;
    }
    scriptLists[34] = scripted;
    test::put(menu::addresses::objectScripts, &scriptListsPointer);
    test::put(menu::addresses::objectScript, &scriptedKind);
    test::put(menu::addresses::keypadRecord, &keypadKind);
}

/* Puts one at so many metres from the player, and into a place of the game's list. */
void putKeypad(int32_t slot, int32_t place, uint32_t code, const Vec3 &step, const void *kind = &keypadKind) {
    Objects::set(slot, 0x70, fake::playerPosition + step);
    records[slot].kind = kind;
    records[slot].code = code;
    scripted[place].object = Objects::object(slot);
    scripted[place].record = &records[slot];
}

void learnThisOne() {
    CHECK(rows::choose("Learn this safe's code"));
}

void putCode(int32_t group, int32_t place, uint32_t name) {
    groups[group].used[place] = name & 0x7fU;
    groups[group].codes[place].name = name;
}

} // namespace

TEST(opensLockedDoorsAndLocksThemAgain) {
    startWithDoors();
    CHECK(rows::choose("Master key"));
    test::frames(30);
    CHECK(!doors[0].locked());
    CHECK(!doors[1].locked());
    CHECK(rows::choose("Master key"));
    test::frame();
    CHECK(doors[0].locked());
    CHECK_EQUAL(doors[0].decides, 0);
}

TEST(givesAMissionItsLockBack) {
    startWithDoors();
    doors[0] = {.isLocked = false, .decides = 1, .answers = 1};
    doors[1] = {.isLocked = false};
    CHECK(rows::choose("Master key"));
    test::frames(30);
    CHECK(!doors[0].locked());
    CHECK_EQUAL(doors[1].decides, 0);
    CHECK(rows::choose("Master key"));
    test::frame();
    CHECK_EQUAL(doors[0].decides, 1);
    CHECK_EQUAL(doors[0].answers, 1);
}

TEST(learnsAllSafeCodesAfterAskingOnce) {
    startWithSafes();
    putCode(0, 3, 0x111);
    putCode(1, 15, 0x222);
    learned.push_back(0x111);
    CHECK(rows::choose("Learn all safe codes"));
    test::frames(60);
    CHECK_EQUAL(learned.size(), 1U);
    CHECK(test::shows(">Learn all safe codes?<"));
    CHECK(test::choose("Yes"));
    test::frames(60);
    CHECK_EQUAL(learned.size(), 2U);
    CHECK_EQUAL(learned.back(), 0x222U);
}

TEST(teachesAllSafeCodesToBothCharacters) {
    startWithSafes();
    partner = partnerPerson;
    putCode(0, 3, 0x111);
    putCode(1, 15, 0x222);
    learned = {0x111, 0x222};
    learnedByPartner = {0x222};
    CHECK(rows::choose("Learn all safe codes"));
    CHECK(test::choose("Yes"));
    test::frames(120);
    CHECK_EQUAL(test::game.message, "You know all safe codes now.");
    CHECK_EQUAL(lessons.size(), 1U);
    CHECK_EQUAL(lessons[0].code, 0x111U);
    CHECK_EQUAL(lessons[0].character, partnerCharacter.lo);
    CHECK_EQUAL(lessons[0].isKept, 1U);
}

TEST(saysWhenNoSafeCodeCanBeLearned) {
    startWithSafes();
    partner = partnerPerson;
    putCode(0, 3, 0x111);
    putCode(0, 4, 0x222);
    canLearn = false;
    CHECK(rows::choose("Learn all safe codes"));
    CHECK(test::choose("Yes"));
    test::frames(120);
    CHECK_EQUAL(test::game.message, "You cannot learn the codes now.");
    CHECK_EQUAL(lessons.size(), 2U); /* one try for each character */
}

TEST(learnsASafeCodeAgainWhenItChanges) {
    startWithSafes();
    partner = partnerPerson;
    putCode(0, 3, 0x111);
    putCode(1, 15, 0x222);
    CHECK(rows::choose("Always know all codes"));
    CHECK(test::choose("Yes"));
    test::frames(120);
    CHECK_EQUAL(learned.size(), 2U);
    CHECK_EQUAL(learnedByPartner.size(), 2U);
    learned = {0x111}; /* the other one has new digits */
    learnedByPartner = {0x111};
    test::frames(500);
    CHECK_EQUAL(learned.size(), 2U);
    CHECK_EQUAL(learnedByPartner.size(), 2U);
    CHECK(rows::choose("Always know all codes"));
    learned.clear();
    test::frames(500);
    CHECK(learned.empty());
}

TEST(asksBeforeItAlwaysKnowsAllCodes) {
    startWithSafes();
    putCode(0, 3, 0x111);
    CHECK(rows::choose("Always know all codes"));
    CHECK(test::shows(">Always know all codes?<"));
    CHECK(test::choose("No"));
    test::frames(120);
    CHECK(learned.empty());
    CHECK(rows::choose("Always know all codes"));
    CHECK(test::choose("Yes"));
    test::frames(120);
    CHECK_EQUAL(learned.size(), 1U);
    CHECK(rows::choose("Always know all codes")); /* off again, without a question */
    CHECK(!test::shows(">Always know all codes?<"));
    learned.clear();
    test::frames(500);
    CHECK(learned.empty());
}

TEST(teachesThePartnerWhoComesLater) {
    startWithSafes();
    putCode(0, 3, 0x111);
    CHECK(rows::choose("Always know all codes"));
    CHECK(test::choose("Yes"));
    test::frames(120);
    CHECK_EQUAL(learned.size(), 1U);
    CHECK(learnedByPartner.empty());
    partner = partnerPerson;
    test::frames(500);
    CHECK_EQUAL(learnedByPartner.size(), 1U);
}

TEST(learnsTheCodeOfTheNearestSafe) {
    startNearSafes();
    putSafe(0, otherCode, {2.5F, 0.0F, 0.0F});
    putSafe(1, bowlingCode, {1.0F, 0.0F, 0.0F});
    learnThisOne();
    CHECK_EQUAL(test::game.message, "The code is 1819. You know it now.");
    CHECK_EQUAL(lessons.size(), 1U);
    CHECK_EQUAL(lessons[0].code, bowlingCode);
    CHECK_EQUAL(lessons[0].character, character.lo);
    CHECK_EQUAL(lessons[0].isKept, 1U);
}

TEST(tellsACodeThatIsKnownAlready) {
    startNearSafes();
    putSafe(0, otherCode, {1.0F, 0.0F, 0.0F});
    learned.push_back(otherCode);
    learnThisOne();
    CHECK_EQUAL(test::game.message, "The code is 40256. You know it already.");
    CHECK(lessons.empty());
}

TEST(saysWhenThereIsNoSafeHere) {
    startNearSafes();
    putSafe(0, bowlingCode, {4.0F, 0.0F, 0.0F});
    putSafe(1, bowlingCode, {0.0F, 0.0F, 2.5F}); /* on another floor */
    putSafe(2, bowlingCode, {1.0F, 0.0F, 0.0F});
    hasLock[2] = false;
    learnThisOne();
    CHECK_EQUAL(test::game.message, "There is no safe near you.");
    CHECK(lessons.empty());
}

TEST(prefersASafeWithACode) {
    startNearSafes();
    putSafe(0, 0, {0.5F, 0.0F, 0.0F});
    learnThisOne();
    CHECK_EQUAL(test::game.message, "This one has no code.");
    putSafe(1, 0x999, {0.6F, 0.0F, 0.0F}); /* that the game does not have */
    learnThisOne();
    CHECK_EQUAL(test::game.message, "This one has no code.");
    putSafe(2, bowlingCode, {1.0F, 0.0F, 0.0F});
    learnThisOne();
    CHECK_EQUAL(test::game.message, "The code is 1819. You know it now.");
}

TEST(learnsNoCodeWithoutACharacter) {
    startNearSafes();
    putSafe(0, bowlingCode, {1.0F, 0.0F, 0.0F});
    character = {};
    learnThisOne();
    CHECK_EQUAL(test::game.message, "You cannot learn it now.");
    CHECK(lessons.empty());
}

TEST(leavesTheSafeOfAMissionAlone) {
    constexpr uint32_t originField = 0x40;
    constexpr uint32_t fromMission = 6U << 18U;
    startNearSafes();
    test::put(values::entityOrigin, originField);
    putSafe(0, bowlingCode, {1.0F, 0.0F, 0.0F});
    Objects::set(0, originField, fromMission);
    learnThisOne();
    CHECK_EQUAL(test::game.message, "This one belongs to a mission.");
    CHECK(lessons.empty());
}

TEST(learnsTheCodeOfTheNearestKeypad) {
    startNearKeypads();
    putKeypad(0, 0, bowlingCode, {2.5F, 0.0F, 0.0F});
    putKeypad(1, 2, otherCode, {1.0F, 0.0F, -0.9F});
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "The code is 40256. You know it now.");
    CHECK_EQUAL(lessons.size(), 1U);
    CHECK_EQUAL(lessons[0].code, otherCode);
    CHECK_EQUAL(lessons[0].character, character.lo);
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "The code is 40256. You know it already.");
}

TEST(saysWhenThereIsNoKeypadHere) {
    startNearKeypads();
    putKeypad(0, 0, bowlingCode, {4.0F, 0.0F, 0.0F});
    putKeypad(1, 1, bowlingCode, {0.0F, 0.0F, 2.5F});             /* on another floor */
    putKeypad(2, 3, bowlingCode, {1.0F, 0.0F, 0.0F}, &otherKind); /* no keypad */
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
    putKeypad(2, 3, 0, {1.0F, 0.0F, 0.0F});
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
    putKeypad(2, 4, bowlingCode, {1.0F, 0.0F, 0.0F}); /* not in the list any more */
    scripted[3] = {.kind = &scriptedKind};
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
    CHECK(lessons.empty());
}

TEST(findsNoKeypadWhileTheGameHasNoList) {
    startNearKeypads();
    scriptLists[34] = nullptr;
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
}

TEST(showsTheCodeOfAStoryKeypad) {
    startNearKeypads();
    putStoryKeypad(0, {1, 8, 8, 6}, {2.5F, 0.0F, 0.0F});
    putStoryKeypad(1, {3, 6, 0, 7, 8, 2}, {1.0F, 0.0F, 0.0F});
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "The code is 360782. Type it in yourself.");
    CHECK(lessons.empty());
}

TEST(learnsTheCodeOfAKeypadThatTheStoryHasToo) {
    startNearKeypads();
    putStoryKeypad(0, {4, 0, 2, 5, 6}, {1.0F, 0.0F, 0.0F});
    putKeypad(0, 0, otherCode, {1.0F, 0.0F, 0.0F});
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "The code is 40256. You know it now.");
    CHECK_EQUAL(lessons.size(), 1U);
}

TEST(leavesOutStoryKeypadsThatAreNotHere) {
    startNearKeypads();
    putStoryKeypad(0, {1, 8, 8, 6}, {4.0F, 0.0F, 0.0F});
    putStoryKeypad(1, {8, 0, 8, 4}, {1.0F, 0.0F, 0.0F});
    std::ranges::fill(keypadScripts[1].handle, uint8_t{0}); /* its keypad is gone */
    putStoryKeypad(2, {1, 12, 3}, {1.0F, 0.0F, 0.0F});      /* no digits */
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
}

TEST(findsNoStoryKeypadInOtherScripts) {
    startNearKeypads();
    putStoryKeypad(0, {1, 8, 8, 6}, {1.0F, 0.0F, 0.0F});
    scriptParts.count = 38;
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
    scriptParts.count = 40;
    keypadList.kind = &otherKind;
    CHECK(rows::choose("Learn this keypad's code"));
    CHECK_EQUAL(test::game.message, "There is no keypad with a code near you.");
}

TEST(showsTheCodeWhenThePlayerComesToAStoryKeypad) {
    startNearKeypads();
    putStoryKeypad(0, {1, 8, 8, 6}, {1.0F, 0.0F, 0.0F});
    test::game.message.clear();
    test::frames(40);
    CHECK_EQUAL(test::game.message, ""); /* the switch is off */
    CHECK(rows::choose("Always know all codes"));
    CHECK(test::choose("Yes"));
    test::frames(40);
    CHECK_EQUAL(test::game.message, "The code is 1886. Type it in yourself.");
    /* Another message in between, as the same one is not sent again while it is on the screen. */
    CHECK(rows::choose("Learn this safe's code"));
    test::frames(40);
    CHECK_EQUAL(test::game.message, "There is no safe near you."); /* only once */
    Objects::set(0, 0x70, fake::playerPosition + Vec3{9.0F, 0.0F, 0.0F});
    test::frames(40);
    Objects::set(0, 0x70, fake::playerPosition + Vec3{1.0F, 0.0F, 0.0F});
    test::frames(40);
    CHECK_EQUAL(test::game.message, "The code is 1886. Type it in yourself.");
    CHECK(rows::choose("Always know all codes"));
}

TEST(namesTheSafeNextToItsPlaceInTheList) {
    test::start();
    for (const CatalogGroup &group : collectibleGroups) {
        if (std::strcmp(group.name, "Safes") == 0) {
            const CatalogEntry &first = group.entries[0];
            CHECK_EQUAL(std::string(nameOfSafeAt(positionOf(first) + Vec3{1.0F, 0.0F, 0.0F})), first.name);
        }
    }
    CHECK(nameOfSafeAt({0.0F, 0.0F, 5000.0F}) == nullptr);
}

TEST(waitsWithSafeCodesWhileTheGameHasManyTexts) {
    startWithSafes();
    for (int32_t place = 0; place < 32; place++) {
        putCode(place / 16, place % 16, 0x1000U + static_cast<uint32_t>(place));
    }
    texts.places = 40;
    CHECK(rows::choose("Learn all safe codes"));
    CHECK(test::choose("Yes"));
    test::frames(400);
    CHECK(!learned.empty());
    CHECK(learned.size() < 32U);
    CHECK(texts.used <= texts.places / 2);
    const size_t before = learned.size();
    test::frames(100);
    CHECK_EQUAL(learned.size(), before);
    for (int32_t i = 0; i < 40; i++) { /* the messages go away */
        texts.used = 1;
        test::frames(20);
        CHECK(texts.used <= texts.places / 2);
    }
    CHECK_EQUAL(learned.size(), 32U);
}
