#include "rows.hpp"
#include "self/body_rating.hpp"
#include "stats/fitness.hpp"
#include "stats/relationship.hpp"

#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include <algorithm>
#include <cstring>

using namespace ol;

/* --- The characters -------------------------------------------------------------------------- */

namespace {

constexpr uint32_t luciaAttributes = 0x2fe5af54;
constexpr uint32_t luciaOwner = 0xd058819f;
constexpr uint32_t luciaStats = 0xb3634b85;
constexpr uint32_t jasonOwner = 0x072b3ff4;
constexpr uint32_t jasonStats = 0x25350e5c;

constexpr uint32_t now = 1'000'000; /* seconds */
constexpr int32_t pointsForLevel = 30;
constexpr int32_t hoursForLevel = 100;
constexpr uint32_t window = hoursForLevel * 360; /* a tenth of it */

struct Pair {
    uint32_t first;
    uint32_t second;
};

/* The game's list of pairs, with as much room as there. */
struct Pairs {
    static constexpr uint32_t capacity = 225;

    struct Memory {
        uint32_t unknown1[2];
        uint32_t capacity;
        uint32_t unknown2[7];
        Pair pairs[Pairs::capacity];
    };

    uint64_t unknown;
    Memory *memory;
    uint32_t count;
};

/* Level, points, and what counts up to the next level. */
struct Training {
    int32_t level;
    int32_t points;
    int32_t sessions;
};

struct FitnessData {
    uint64_t unknown1;
    uint32_t owner;
    uint32_t unknown2[4];
    Training strength;
    Training cardio;
    int32_t focus[2];
    uint32_t unknown3[7];
    Pairs *logs[3];
    Pairs *timers;
};

struct CharacterObject {
    uint32_t unknown1[3];
    uint32_t owner;
    uint32_t unknown2;
    uint32_t stats;
    uint32_t unknown3[14];
    FitnessData *data;
    uint64_t unknown4;
    uint32_t time;
    uint32_t unknown5[7];
    uint8_t isTired;
    uint8_t isHungry;
    uint8_t unknown6[14];
};

static_assert(offsetof(FitnessData, strength) == 8 + 0x14, "characters must match the game");
static_assert(offsetof(FitnessData, timers) == 8 + 0x68, "characters must match the game");
static_assert(offsetof(CharacterObject, data) == 0x50, "characters must match the game");
static_assert(offsetof(CharacterObject, isTired) == 0x80, "characters must match the game");

/* The part of the game's memory that has the characters somewhere. */
struct MemoryPart {
    const void *start;
    uint64_t unknown[6];
    uint64_t size;
};

constexpr int32_t logs = 3;

alignas(16) uint8_t gameMemory[0x20000];
const MemoryPart memoryPart = {.start = gameMemory, .unknown = {}, .size = sizeof gameMemory};

struct Someone {
    FitnessData data;
    Pairs lists[logs + 1]; /* the last one has the timers */
    Pairs::Memory memory[logs + 1];
};

Someone people[characterCount];

int32_t attributes[64]; /* of Lucia */
int32_t profileState;
float profile;
int32_t statsSet;
int32_t levelsChanged;

Someone &of(Character who) {
    return people[static_cast<int32_t>(who)];
}

FitnessData &lucia() {
    return of(Character::Lucia).data;
}

CharacterObject &objectOf(Character who) {
    constexpr size_t luciaPlace = 0x500;
    constexpr size_t jasonPlace = 0x1f000;
    return *reinterpret_cast<CharacterObject *>(&gameMemory[who == Character::Lucia ? luciaPlace : jasonPlace]);
}

void make(Character who, uint32_t owner, uint32_t stats) {
    constexpr uint32_t timers[] = {9, 8, 3, 0};
    Someone &someone = of(who);
    someone = {};
    someone.data.owner = owner;
    for (int32_t i = 0; i <= logs; i++) {
        someone.memory[i].capacity = Pairs::capacity;
        someone.lists[i].memory = &someone.memory[i];
    }
    for (int32_t i = 0; i < logs; i++) {
        someone.data.logs[i] = &someone.lists[i];
    }
    Pairs &timerList = someone.lists[logs];
    for (const uint32_t timer : timers) {
        timerList.memory->pairs[timerList.count++] = {.first = now + 5, .second = timer};
    }
    someone.data.timers = &timerList;

    CharacterObject &object = objectOf(who);
    object = {};
    object.owner = owner;
    object.stats = stats;
    object.data = &someone.data;
    object.time = now;
}

/* Of Lucia, or 0 when it is not running. */
uint32_t timer(uint32_t kind) {
    const Pairs &timers = *lucia().timers;
    for (uint32_t i = 0; i < timers.count; i++) {
        if (timers.memory->pairs[i].second == kind) {
            return timers.memory->pairs[i].first;
        }
    }
    return 0;
}

void putNatives() {
    test::put(
        menu::natives::characterAttribute, +[](NativeContext *context) {
            context->result[0].i = context->args[0].u == luciaAttributes ? attributes[context->args[1].i] : 0;
        });
    test::put(
        menu::natives::characterSetAttribute, +[](NativeContext *context) {
            if (context->args[0].u == luciaAttributes) {
                attributes[context->args[1].i] = static_cast<int32_t>(context->args[2].i);
            }
        });
    test::put(menu::natives::statSet, +[](NativeContext * /*context*/) { statsSet++; });
    test::put(menu::natives::profileTier, +[](NativeContext *context) { context->result[0].i = 4; });
    test::put(menu::natives::profileState, +[](NativeContext *context) { context->result[0].i = profileState; });
    test::put(
        menu::natives::profileSetState,
        +[](NativeContext *context) { profileState = static_cast<int32_t>(context->args[1].i); });
    test::put(menu::natives::profileSet, +[](NativeContext *context) { profile = context->args[1].f; });
    test::put(
        menu::natives::fitnessLevel, +[](NativeContext *context) {
            static const int32_t rules[] = {0, 0, pointsForLevel, hoursForLevel};
            constexpr uint64_t strengthKind = 1;
            const Character who = context->args[0].u == luciaOwner ? Character::Lucia : Character::Jason;
            const Skill skill = context->args[1].u == strengthKind ? Skill::Strength : Skill::Cardio;
            const bool isLevel = context->args[2].i < mostLevelOf(who, skill);
            std::memcpy(context->args[3].p, &isLevel, sizeof isLevel);
            context->result[0].u = reinterpret_cast<uintptr_t>(rules);
        });
    test::put(menu::natives::fitnessLevelChanged, +[](NativeContext * /*context*/) { levelsChanged++; });
}

void openLucia() {
    test::start();
    std::ranges::fill(gameMemory, uint8_t{0});
    make(Character::Lucia, luciaOwner, luciaStats);
    make(Character::Jason, jasonOwner, jasonStats);
    std::ranges::fill(attributes, 0);
    profileState = 0;
    statsSet = 0;
    levelsChanged = 0;
    test::put(menu::addresses::fitnessMemory, &memoryPart);
    putNatives();
    test::openMenu();
    CHECK(rows::choose("Story & progress"));
    CHECK(rows::choose("Lucia"));
    test::frames(60);
}

void change(const char *row, uint32_t button, int32_t times = 1) {
    CHECK(rows::select(row));
    for (int32_t i = 0; i < times; i++) {
        test::press(button);
    }
}

} // namespace

TEST(changesAttributesEverywhereTheGameKeepsThem) {
    openLucia();
    change("Max stamina", buttons::padRight);
    CHECK_EQUAL(attributes[1], 10);
    CHECK_EQUAL(attributes[31], 10);
    CHECK_EQUAL(statsSet, 2);
}

TEST(changesAProfileThatCouldOnlyGetWorse) {
    openLucia();
    profileState = 3;
    change("Criminal profile", buttons::padRight);
    CHECK_EQUAL(profileState, 0);
    CHECK_EQUAL(profile, -26.0F);
}

TEST(givesProgressAndKeepsItWithANewLevel) {
    openLucia();
    Pairs &log = *lucia().logs[0];
    log.count = 100;
    log.memory->pairs[5].second = 7;
    change("Strength progress", buttons::padRight, 5);
    CHECK_EQUAL(lucia().strength.sessions, 1);
    CHECK_EQUAL(lucia().strength.points, 15);
    CHECK_EQUAL(log.memory->pairs[5].second, 0);
    CHECK_EQUAL(log.memory->pairs[99].second, 15);

    change("Strength level", buttons::padRight);
    CHECK_EQUAL(lucia().strength.level, 1);
    CHECK_EQUAL(lucia().strength.sessions, 1);
    CHECK_EQUAL(lucia().strength.points, 15);
    CHECK_EQUAL(levelsChanged, 1);
    CHECK_EQUAL(of(Character::Jason).data.strength.level, 0);
}

TEST(onlyTheStrengthOfLuciaHasAFifthLevel) {
    openLucia();
    change("Strength level", buttons::padRight, 4);
    CHECK_EQUAL(lucia().strength.level, 4);
    CHECK_EQUAL(lucia().unknown2[0], 0U); /* the body type stays the game's */
    change("Strength time left", buttons::padRight);
    CHECK_EQUAL(timer(1), now + window);
    change("Cardio level", buttons::padRight, 3);
    CHECK_EQUAL(lucia().cardio.level, 3);
    test::press(buttons::padRight);
    CHECK(lucia().cardio.level < 4);

    test::press(buttons::circle);
    CHECK(rows::choose("Jason"));
    test::frames(60);
    change("Strength level", buttons::padRight, 3);
    CHECK_EQUAL(of(Character::Jason).data.strength.level, 3);
    test::press(buttons::padRight);
    CHECK(of(Character::Jason).data.strength.level < 4);
}

TEST(maxAllNeitherGivesNorTakesTheFifthLevel) {
    openLucia();
    CHECK(rows::choose("Max out everything"));
    CHECK_EQUAL(lucia().strength.level, 3);
    CHECK_EQUAL(lucia().cardio.level, 3);
    change("Strength level", buttons::padRight);
    CHECK_EQUAL(lucia().strength.level, 4);
    CHECK(rows::choose("Max out everything"));
    CHECK_EQUAL(lucia().strength.level, 4);
    CHECK_EQUAL(lucia().cardio.level, 3);
}

TEST(lockFitnessKeepsTheFifthLevel) {
    openLucia();
    change("Strength level", buttons::padRight, 4);
    CHECK(rows::choose("Lock fitness"));
    lucia().strength.level = 3; /* the game took a level */
    test::frames(31);
    CHECK_EQUAL(lucia().strength.level, 4);
    CHECK(rows::choose("Lock fitness"));
}

TEST(opensATrainingWindow) {
    openLucia();
    change("Strength time left", buttons::padRight);
    CHECK_EQUAL(timer(1), now + window);
    change("Cardio time left", buttons::padRight);
    CHECK_EQUAL(timer(0), now + window);
    CHECK_EQUAL(lucia().timers->count, 5);
}

TEST(locksFitnessAndSkipsTheCooldown) {
    openLucia();
    change("Focus level", buttons::padRight);
    CHECK(rows::choose("Lock fitness"));
    CHECK(rows::choose("No training cooldown"));
    lucia().focus[0] = 0;
    test::frames(31);
    CHECK_EQUAL(lucia().focus[0], 1);
    CHECK_EQUAL(timer(3), now - 60);

    CHECK(rows::choose("Lock fitness"));
    CHECK(rows::choose("No training cooldown"));
    lucia().focus[0] = 0;
    test::frames(31);
    CHECK_EQUAL(lucia().focus[0], 0);
}

TEST(makesThemTiredAndHungry) {
    constexpr uint32_t sleep = 8;
    constexpr uint32_t meal = 9;
    openLucia();
    change("Condition", buttons::padLeft); /* round to the last one */
    test::frames(31);
    CHECK_EQUAL(objectOf(Character::Lucia).isTired, 1);
    CHECK_EQUAL(objectOf(Character::Lucia).isHungry, 1);
    CHECK(timer(sleep) < now);
    CHECK(timer(meal) < now);

    change("Condition", buttons::padRight, 2);
    test::frames(31);
    CHECK_EQUAL(objectOf(Character::Lucia).isHungry, 0);
    CHECK_EQUAL(timer(sleep), now);
    test::press(buttons::padLeft);
}

/* --- Their relationship ---------------------------------------------------------------------- */

namespace {

/* What the game keeps about it. */
struct RelationshipData {
    uint8_t unknown1[0x188];
    int32_t max;
    int32_t min;
    uint8_t unknown2;
    uint8_t isLocked;
    uint8_t unknown3[0x6e];
};

static_assert(offsetof(RelationshipData, isLocked) == 0x191, "relationships must match the game");

RelationshipData together;
const void *togetherPointer = &together;
int32_t points;
int32_t shownTier;

int32_t firstOf(const NativeContext *context) {
    return static_cast<int32_t>(context->args[0].i);
}

} // namespace

TEST(changesARelationshipThatTheStoryLimits) {
    test::start();
    together = {.max = 50, .min = 0, .isLocked = 1};
    points = 40;
    shownTier = -1;
    test::put(menu::addresses::relationship, &togetherPointer);
    test::put(
        menu::natives::relationshipPoints,
        +[](NativeContext *context) { context->result[0].f = static_cast<float>(points); });
    test::put(
        menu::natives::relationshipSetPoints, +[](NativeContext *context) {
            const int32_t wanted = firstOf(context);
            if (together.isLocked == 0 && wanted <= together.max && wanted >= together.min) {
                points = wanted;
            }
        });
    test::put(
        menu::natives::relationshipSetTier,
        +[](NativeContext *context) { shownTier = together.isLocked == 0 ? firstOf(context) : -1; });
    test::put(menu::natives::relationshipSetMax, +[](NativeContext *context) { together.max = firstOf(context); });
    test::put(menu::natives::relationshipSetMin, +[](NativeContext *context) { together.min = firstOf(context); });
    test::openMenu();
    CHECK(rows::choose("Story & progress"));
    test::frames(31);
    change("Relationship", buttons::padRight);
    CHECK_EQUAL(points, 73);
    CHECK_EQUAL(together.max, 50);
    test::frames(11);
    CHECK_EQUAL(shownTier, 2);
    CHECK_EQUAL(together.isLocked, 1);
}

TEST(makesIntimacyReadyAndSetsHomeWaypoint) {
    using ClearCondition = test::Recorded<menu::natives::conditionClear>;
    using ClearDrunk = test::Recorded<menu::natives::pedClearDrunk>;
    using Waypoint = test::Recorded<menu::natives::setWaypoint>;
    using Gain = test::Recorded<menu::natives::relationshipGain>;
    test::start();
    together = {.max = 50, .min = 0, .isLocked = 1};
    points = 20;
    shownTier = -1;
    ClearCondition::use();
    ClearDrunk::use();
    Waypoint::use();
    Gain::use();
    test::put(menu::addresses::relationship, &togetherPointer);
    test::put(
        menu::natives::relationshipPoints,
        +[](NativeContext *context) { context->result[0].f = static_cast<float>(points); });
    test::put(
        menu::natives::relationshipSetPoints, +[](NativeContext *context) {
            const int32_t wanted = firstOf(context);
            if (together.isLocked == 0 && wanted <= together.max && wanted >= together.min) {
                points = wanted;
            }
        });
    test::put(
        menu::natives::relationshipSetTier,
        +[](NativeContext *context) { shownTier = together.isLocked == 0 ? firstOf(context) : -1; });
    test::put(menu::natives::relationshipSetMax, +[](NativeContext *context) { together.max = firstOf(context); });
    test::put(menu::natives::relationshipSetMin, +[](NativeContext *context) { together.min = firstOf(context); });
    test::put(menu::natives::relationshipState, +[](NativeContext *context) { context->result[0].i = 1; });
    test::put(
        menu::natives::conditionActive, +[](NativeContext *context) {
            const auto hash = static_cast<uint32_t>(context->args[0].u);
            context->result[0].u = hash == 0x710bcfe7U || hash == 0x954f931dU ? 1 : 0;
        });
    test::put(menu::natives::locationClosest, +[](NativeContext *context) { context->result[0].u = 7; });
    test::put(
        menu::natives::locationPlace, +[](NativeContext *context) {
            const Vec3 home = {.x = 120.0F, .y = 340.0F, .z = 12.0F};
            const Handle packed = __builtin_bit_cast(Handle, home);
            context->result[0].u = packed.lo;
            context->result[1].u = packed.hi;
        });
    test::put(menu::natives::statModeActive, +[](NativeContext *context) { context->result[0].u = 1; });
    test::putRest(needs<intimacyNeeds>);
    test::openMenu();
    CHECK(rows::choose("Story & progress"));
    /* First asks Yes/No; No changes nothing. */
    CHECK(rows::choose("Intimacy ready"));
    CHECK(test::shows(">Make intimacy ready?<"));
    CHECK(rows::choose("No"));
    CHECK_EQUAL(points, 20);
    CHECK_EQUAL(ClearCondition::count, 0);
    CHECK_EQUAL(Waypoint::count, 0);

    /* Confirming Yes applies everything and schedules follow-up nudges. */
    CHECK(rows::choose("Intimacy ready"));
    CHECK(rows::choose("Yes"));
    CHECK_EQUAL(points, 100);
    CHECK_EQUAL(ClearCondition::count, 2);
    CHECK_EQUAL(ClearDrunk::count, 1);
    CHECK_EQUAL(Waypoint::count, 1);
    CHECK(test::game.message.find("BLIP_EMOJI_INTIMACY_ACTION_01_STATIC") != std::string::npos);
    for (int32_t i = 0; i < 25; i++) {
        test::game.clock += 100'000;
        test::frame();
    }
    CHECK_EQUAL(Gain::count, 2);
}

TEST(keepsTheChosenRatingsOfTheBody) {
    openLucia();
    test::putRest(needs<bodyRatingNeeds>);
    test::frame();
    uint32_t &type = lucia().unknown2[0];
    uint32_t &fat = lucia().unknown2[1];
    uint32_t &shown = objectOf(Character::Lucia).unknown5[2];
    type = 6; /* Medium muscle with High fat */
    fat = 2;
    shown = 6;
    change("Muscle rating", buttons::padRight, 4); /* Max, and the fat stays the game's */
    test::frames(31);
    CHECK_EQUAL(type, 14U);
    CHECK_EQUAL(fat, 2U);
    CHECK_EQUAL(shown, 14U);
    CHECK_EQUAL(keptBodyTypes[0], 14);

    type = 7; /* the game worked it out again, with more fat */
    fat = 3;
    test::frames(31);
    CHECK_EQUAL(type, 15U);
    CHECK_EQUAL(fat, 3U);
    CHECK_EQUAL(shown, 15U);

    change("Body fat rating", buttons::padRight); /* Low */
    test::frames(31);
    CHECK_EQUAL(type, 12U);
    CHECK_EQUAL(fat, 0U);
    CHECK_EQUAL(shown, 12U);
    CHECK_EQUAL(of(Character::Jason).data.unknown2[0], 0U);

    change("Muscle rating", buttons::padRight, 2); /* past Max Enhanced, round to the game's own */
    change("Body fat rating", buttons::padLeft);
    type = 5;
    fat = 1;
    test::frames(31);
    CHECK_EQUAL(type, 5U);
    CHECK_EQUAL(shown, 12U);
    CHECK_EQUAL(keptBodyTypes[0], BodyRating::noType);
}

TEST(enhancedMuscleIsOneBodyType) {
    openLucia();
    test::putRest(needs<bodyRatingNeeds>);
    test::frame();
    uint32_t &type = lucia().unknown2[0];
    uint32_t &fat = lucia().unknown2[1];
    uint32_t &shown = objectOf(Character::Lucia).unknown5[2];
    const auto strength = Fitness::of(Character::Lucia).read(Skill::Strength).level;
    type = 7; /* Medium muscle with Max fat */
    fat = 3;
    shown = 7;
    change("Muscle rating", buttons::padLeft); /* the last one */
    test::frames(31);
    CHECK_EQUAL(type, 16U);
    CHECK_EQUAL(fat, 0U);
    CHECK_EQUAL(shown, 16U);
    CHECK_EQUAL(Fitness::of(Character::Lucia).read(Skill::Strength).level, strength);

    change("Body fat rating", buttons::padRight, 4); /* there is no such type with more fat */
    test::frames(31);
    CHECK_EQUAL(type, 16U);
    CHECK_EQUAL(fat, 0U);

    change("Muscle rating", buttons::padLeft); /* Max, and the chosen fat counts again */
    test::frames(31);
    CHECK_EQUAL(type, 15U);
    CHECK_EQUAL(fat, 3U);
}

TEST(leavesEnhancedMuscleWithOneRatingAlone) {
    constexpr int32_t enhanced = BodyRating::enhancedType;
    CHECK_EQUAL((BodyRating{.muscle = 1}.typeWith(enhanced)), 0);
    CHECK_EQUAL((BodyRating{.fat = 4}.typeWith(enhanced)), enhanced);
    CHECK_EQUAL((BodyRating{.fat = 4}.typeWith(enhanced + 1)), BodyRating::noType);
    CHECK_EQUAL((BodyRating{}.typeWith(enhanced)), BodyRating::noType);
}

TEST(savesTheRatingsOfEachCharacter) {
    openLucia();
    test::putRest(needs<bodyRatingNeeds>);
    test::frame();
    change("Muscle rating", buttons::padRight, 4);
    change("Body fat rating", buttons::padRight, 2);
    test::press(buttons::circle);
    CHECK(rows::choose("Jason"));
    change("Muscle rating", buttons::padLeft); /* from the game's own to the last one */
    test::press(test::openCombo);
    const std::string &saved = test::game.saved;
    CHECK(saved.find("muscle_rating_lucia=4\n") != std::string::npos);
    CHECK(saved.find("fat_rating_lucia=2\n") != std::string::npos);
    CHECK(saved.find("muscle_rating_jason=4\n") != std::string::npos);
    CHECK(saved.find("fat_rating_jason=0\n") != std::string::npos);
}
