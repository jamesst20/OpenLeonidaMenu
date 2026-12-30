#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "rows.hpp"
#include "weapon/sleep_bullets.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <vector>

/* Bullets that knock people out, and that they survive. */

using namespace ol;

namespace {

using People = test::FakeEntities<2>;

constexpr uint32_t firstId = 77;
constexpr uint32_t otherId = 78;
constexpr uint32_t thirdId = 79;
constexpr size_t idField = 0x9c;
constexpr uint8_t sparing = 0x8;
constexpr uint8_t ofTheGame = 0x5; /* other switches */

struct Rules {
    struct Rule {
        float done;
        float taken;
        uint8_t flags;
    };
    static_assert(sizeof(Rule) == 12);

    uint8_t unknown[0xe0];
    Rule rules[19];
};

struct Damage {
    uint8_t unknown[0x110];
    Rules *rules;
};

struct Hit {
    uint8_t unknown[8];
    uintptr_t attacker;
    uint8_t unknown2[8];
    uint32_t kind; /* pretends to be the mode, which decides it here */
    uint32_t weapon;
    uint8_t unknown3[0x10];
    uint32_t time;
    uint8_t unknown4[0x24];
};
static_assert(sizeof(Hit) == 0x58);

struct Hits {
    Hit hits[10];
    int32_t count;
};

struct History {
    uint8_t unknown[0x10];
    Hits *hits;
};

/* One call of the native that knocks somebody out. */
struct KnockOut {
    Handle person;
    int32_t milliseconds;
    bool isForever;
};

constexpr uint32_t bulletKind = 4;
constexpr uint32_t explosionKind = 7;
constexpr uint32_t human = 0xf6a70676;
constexpr size_t archetypeField = 0x20;
constexpr size_t speciesField = 0x64;

Hits hitsOf[2]; /* of the two people */
History historyOf[2];
uint32_t gameTime;
std::vector<KnockOut> knockOuts;
int32_t healthOf[2];
bool isAsleep[2];
alignas(8) uint8_t archetypes[2][0x80];

Rules rulesOf[2];
Damage damageOf[2];
int32_t timesMade;
bool hasRoom;
Handle played;

uintptr_t findDamage(uint32_t id) {
    return id == firstId || id == otherId ? reinterpret_cast<uintptr_t>(&damageOf[id - firstId]) : 0;
}

uintptr_t makeRules(uintptr_t damage) {
    auto *const owner = reinterpret_cast<Damage *>(damage);
    if (!hasRoom) {
        return 0;
    }
    timesMade++;
    owner->rules = &rulesOf[owner - damageOf];
    return reinterpret_cast<uintptr_t>(owner->rules);
}

/* Whether the switch is on for bullets, and only for those, with the other switches as they were. */
bool areSpared(const Rules &rules, bool on) {
    for (int32_t kind = 0; kind < 19; kind++) {
        const bool isBullet = kind >= 4 && kind <= 6;
        if (rules.rules[kind].flags != (on && isBullet ? ofTheGame | sparing : ofTheGame)) {
            return false;
        }
    }
    return true;
}

uintptr_t findHistory(uint32_t id) {
    return id == otherId || id == thirdId ? reinterpret_cast<uintptr_t>(&historyOf[id - otherId]) : 0;
}

uint32_t kindOf(uint32_t mode, uint32_t /*weapon*/, uint32_t /*otherwise*/, uint32_t /*flags*/) {
    return mode;
}

int32_t slotOf(const NativeContext &context) {
    Handle person;
    std::memcpy(&person, context.args, sizeof person);
    return person == People::handle(1) ? 1 : 0;
}

void knockOut(NativeContext *context) {
    KnockOut &call = knockOuts.emplace_back();
    std::memcpy(&call.person, context->args, sizeof call.person);
    std::memcpy(&call.milliseconds, &context->args[2], sizeof call.milliseconds);
    std::memcpy(&call.isForever, &context->args[3], sizeof call.isForever);
    isAsleep[slotOf(*context)] = true;
}

void setSpecies(int32_t slot, uint32_t species) {
    std::memcpy(archetypes[slot] + speciesField, &species, sizeof species);
}

uintptr_t playerObject() {
    return reinterpret_cast<uintptr_t>(fake::playerObject);
}

/* Somebody hits one of the two people. */
void hit(int32_t slot, uintptr_t attacker = playerObject(), uint32_t kind = bulletKind) {
    Hits &hits = hitsOf[slot];
    hits.hits[hits.count++] = {.unknown = {},
                               .attacker = attacker,
                               .unknown2 = {},
                               .kind = kind,
                               .weapon = 1,
                               .unknown3 = {},
                               .time = gameTime,
                               .unknown4 = {}};
}

/* A frame in which the time goes on. */
void nextFrame() {
    gameTime += 33;
    test::frame();
}

void startPeople() {
    std::memset(hitsOf, 0, sizeof hitsOf);
    std::memset(archetypes, 0, sizeof archetypes);
    gameTime = 1000;
    knockOuts.clear();
    for (int32_t slot = 0; slot < 2; slot++) {
        historyOf[slot].hits = &hitsOf[slot];
        healthOf[slot] = 100;
        isAsleep[slot] = false;
        People::set(slot, idField, otherId + static_cast<uint32_t>(slot));
        People::set(slot, fake::kindField, EntityKind::Person);
        People::set(slot, archetypeField, reinterpret_cast<uintptr_t>(archetypes[slot]));
        setSpecies(slot, human);
    }
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeSpecies, speciesField);
    test::put(menu::addresses::damageHistory, findHistory);
    test::put(menu::addresses::damageKind, kindOf);
    test::put(menu::addresses::gameTime, &gameTime);
    test::put(menu::values::damageHits, offsetof(History, hits));
    test::put(menu::values::damageHitCount, offsetof(Hits, count));
    test::put(menu::natives::pedKnockOut, knockOut);
    test::put(
        menu::natives::pedIsKnockedOut,
        +[](NativeContext *context) { context->result[0].u = isAsleep[slotOf(*context)] ? 1 : 0; });
    test::put(
        natives::entityHealth, +[](NativeContext *context) { context->result[0].i = healthOf[slotOf(*context)]; });
}

void openBullets() {
    test::start();
    std::memset(rulesOf, 0, sizeof rulesOf);
    std::memset(damageOf, 0, sizeof damageOf);
    for (Rules &rules : rulesOf) {
        for (Rules::Rule &rule : rules.rules) {
            rule = {.done = 1.0F, .taken = 1.0F, .flags = ofTheGame};
        }
    }
    timesMade = 0;
    hasRoom = true;
    played = fake::player;
    People::use(EntityKind::Person);
    startPeople();
    std::memcpy(fake::playerObject + idField, &firstId, sizeof firstId);
    test::put(
        natives::playerHandle, +[](NativeContext *context) { std::memcpy(context->result, &played, sizeof played); });
    test::put(values::entityId, idField);
    test::put(menu::addresses::personDamage, findDamage);
    test::put(menu::addresses::damageRulesMake, makeRules);
    test::put(menu::values::damageRules, offsetof(Damage, rules));
    test::put(menu::values::damageRuleFlags, offsetof(Rules, rules) + offsetof(Rules::Rule, flags));
    test::putRest(needs<sleepBulletNeeds>);
    test::openMenu();
}

constexpr const char *row = "Sleep bullets";

} // namespace

TEST(sparesPeopleFromBulletsOnly) {
    openBullets();
    test::frames(5);
    CHECK_EQUAL(timesMade, 0);

    CHECK(rows::choose(row));
    test::frames(5);
    CHECK_EQUAL(timesMade, 1);
    CHECK(areSpared(rulesOf[0], true));

    CHECK(rows::choose(row));
    CHECK(areSpared(rulesOf[0], false));
    CHECK_EQUAL(rulesOf[0].rules[4].done, 1.0F);
    CHECK_EQUAL(rulesOf[0].rules[4].taken, 1.0F);
}

TEST(sparesPeopleAgainAfterTheGameMadeNewRules) {
    openBullets();
    damageOf[0].rules = &rulesOf[0];
    CHECK(rows::choose(row));
    CHECK_EQUAL(timesMade, 0);
    CHECK(areSpared(rulesOf[0], true));

    damageOf[0].rules = &rulesOf[1];
    test::frame();
    CHECK(areSpared(rulesOf[1], true));
}

TEST(takesSleepBulletsAlongToAnotherCharacter) {
    openBullets();
    CHECK(rows::choose(row));
    played = People::handle(0);
    test::frame();
    CHECK(areSpared(rulesOf[0], false));
    CHECK(areSpared(rulesOf[1], true));

    CHECK(rows::choose(row));
    CHECK(areSpared(rulesOf[1], false));
}

/* The memory may belong to somebody else by then. */
TEST(leavesTheRulesOfSomebodyWhoIsGoneAlone) {
    openBullets();
    played = People::handle(0);
    CHECK(rows::choose(row));
    CHECK(areSpared(rulesOf[1], true));

    played = fake::player;
    test::put(addresses::entityObject, fake::entityObject);
    test::frame();
    CHECK(areSpared(rulesOf[1], true));
    CHECK(areSpared(rulesOf[0], true));
}

TEST(waitsForRoomForTheRules) {
    openBullets();
    hasRoom = false;
    CHECK(rows::choose(row));
    test::frames(5);
    CHECK(areSpared(rulesOf[0], false));

    hasRoom = true;
    test::frame();
    CHECK(areSpared(rulesOf[0], true));
}

TEST(knocksPeopleOutAtTheFirstBullet) {
    openBullets();
    CHECK(rows::choose(row));
    nextFrame();
    CHECK(knockOuts.empty());

    hit(0);
    nextFrame();
    CHECK_EQUAL(knockOuts.size(), 1U);
    CHECK(knockOuts[0].person == People::handle(0));
    CHECK(knockOuts[0].milliseconds >= 60'000);
    CHECK(!knockOuts[0].isForever);

    for (int32_t i = 0; i < 5; i++) {
        nextFrame();
    }
    CHECK_EQUAL(knockOuts.size(), 1U);
}

TEST(knocksOutSeveralPeopleInOneFrame) {
    openBullets();
    CHECK(rows::choose(row));
    nextFrame();
    for (int32_t pellet = 0; pellet < 5; pellet++) {
        hit(0);
        hit(1);
    }
    nextFrame();
    CHECK_EQUAL(knockOuts.size(), 2U);
    CHECK(knockOuts[0].person == People::handle(0));
    CHECK(knockOuts[1].person == People::handle(1));
}

TEST(findsTheBulletBetweenOtherHits) {
    openBullets();
    CHECK(rows::choose(row));
    nextFrame();
    hit(0);
    hit(0, People::object(1));
    nextFrame();
    CHECK_EQUAL(knockOuts.size(), 1U);
}

TEST(leavesPeopleAwakeAfterOtherHarm) {
    openBullets();
    CHECK(rows::choose(row));
    nextFrame();
    hit(0, People::object(1));
    hit(1, playerObject(), explosionKind);
    nextFrame();
    CHECK(knockOuts.empty());
}

TEST(forgetsHitsFromBeforeSleepBullets) {
    openBullets();
    hit(0);
    nextFrame();
    CHECK(rows::choose(row));
    nextFrame();
    nextFrame();
    CHECK(knockOuts.empty());

    CHECK(rows::choose(row));
    hit(0);
    nextFrame();
    nextFrame();
    CHECK(knockOuts.empty());
}

TEST(leavesSleepersAnimalsAndTheDeadAlone) {
    openBullets();
    CHECK(rows::choose(row));
    nextFrame();
    isAsleep[0] = true;
    healthOf[1] = 0;
    hit(0);
    hit(1);
    nextFrame();
    CHECK(knockOuts.empty());

    healthOf[1] = 100;
    setSpecies(1, human + 1);
    hit(1);
    nextFrame();
    CHECK(knockOuts.empty());
}

TEST(knocksNobodyOutTwiceWhileTheTimeStandsStill) {
    openBullets();
    CHECK(rows::choose(row));
    nextFrame();
    hit(0);
    nextFrame();
    isAsleep[0] = false; /* the game has not begun with it yet */
    test::frames(5);
    CHECK_EQUAL(knockOuts.size(), 1U);
}

TEST(knocksOutWhomAnotherCharacterShoots) {
    openBullets();
    CHECK(rows::choose(row));
    played = People::handle(0);
    nextFrame();
    hit(1, People::object(0));
    hit(0, People::object(0));
    nextFrame();
    CHECK_EQUAL(knockOuts.size(), 1U);
    CHECK(knockOuts[0].person == People::handle(1));
}
