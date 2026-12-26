#include "check.hpp"
#include "fitness/records.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <string>
#include <vector>

using namespace ol;
using fitness::AppRecord;
using fitness::Skill;
using fitness::Who;

namespace {

constexpr int32_t clockNow = 1'566'325'405;
constexpr int32_t hour = 3600;

/* The parts of the game's memory, as they were seen on a console with 01.003.001. */
struct Memory {
    alignas(16) uint8_t scripts[0x4000] = {};
    alignas(16) uint8_t manager[0x40] = {};
    alignas(16) uint8_t blocks[2 * 0x6b8] = {};
    alignas(16) uint8_t stats[2][3][2][0x60] = {};
    alignas(16) uint8_t bodies[2][0x40] = {};
    alignas(16) uint8_t kinds[2][0x80] = {};
    alignas(16) uint8_t bond[0x200] = {};
    uintptr_t scriptStart = 0;
    uint64_t scriptSize = sizeof scripts;
    uintptr_t managerAt = 0;
    uintptr_t bondAt = 0;
};

Memory data;

template <typename T> void set(uint8_t *place, T value) {
    std::memcpy(place, &value, sizeof value);
}

int32_t numberAt(const uint8_t *place) {
    int32_t value = 0;
    std::memcpy(&value, place, sizeof value);
    return value;
}

uintptr_t at(const uint8_t *place) {
    return reinterpret_cast<uintptr_t>(place);
}

uint8_t *recordIn(int32_t i) {
    return data.scripts + 0x1008 + (i * 0x400);
}

/* A list with its pairs. */
uint8_t *addList(uint8_t *field, uint32_t place, std::vector<std::pair<int32_t, int32_t>> pairs) {
    uint8_t *const list = data.scripts + place;
    uint8_t *const pairData = list + 0x20;
    set(field, at(list));
    set(list + 0x8, at(pairData));
    set(list + 0x10, static_cast<uint32_t>(pairs.size()));
    set<uint32_t>(pairData + 0x8, 11);
    for (size_t i = 0; i < pairs.size(); i++) {
        set(pairData + 0x28 + (i * 8), pairs[i].first);
        set(pairData + 0x2c + (i * 8), pairs[i].second);
    }
    return pairData + 0x28;
}

uint8_t *times[2];
uint8_t *amounts[2];

/* Lucia is the first of the blocks, and her object comes first. */
void fill() {
    data = {};
    constexpr uint32_t names[2] = {0xd058819f, 0x072b3ff4};
    constexpr uint32_t persons[2] = {0xb3634b85, 0x25350e5c};
    constexpr int32_t levels[2][3] = {{2, 3, 1}, {3, 3, 2}};
    constexpr uint64_t models[2] = {0x6b13b6b43f959856, 0xfbf1dae41545b75d};
    constexpr int32_t values[2][3] = {{90, 100, 75}, {95, 93, 75}};
    for (int32_t i = 0; i < 2; i++) {
        uint8_t *const object = data.scripts + 0x100 + (i * 0xa0);
        uint8_t *const record = recordIn(i);
        set(data.scripts + 0x80 + (i * 8) + 4, names[i]); /* the name alone, which is not an object */
        set(object + 0xc, names[i]);
        set(object + 0x14, persons[i]);
        set(object + 0x50, at(record - 8));
        set(object + 0x60, clockNow);
        set(record, names[i]);
        for (int32_t k = 0; k < 3; k++) {
            set(record + 0x14 + (k * 12), levels[i][k]);
        }
        set(record + 0x24, 28);
        set(record + 0x30, 91);
        times[i] = addList(record + 0x68, 0x2000 + (i * 0x800),
                           {{clockNow + hour, 1}, {clockNow + (40 * hour), 0}, {clockNow - 5, 9}, {clockNow + 900, 3}});
        amounts[i] = addList(record + 0x58, 0x2200 + (i * 0x800), {{clockNow - 9, 10}, {clockNow - 8, 18}});

        uint8_t *const block = data.blocks + (i * 0x6b8);
        set(block + 0x8, at(data.bodies[i]));
        set(data.bodies[i] + 0x20, at(data.kinds[i]));
        set(data.kinds[i] + 0x60, models[i]);
        for (int32_t k = 0; k < 3; k++) {
            for (int32_t copy = 0; copy < 2; copy++) {
                uint8_t *const stat = data.stats[i][k][copy];
                set(block + (copy == 0 ? 0x30 : 0x120) + (k * 8), at(stat));
                set(stat + 0x8, at(block));
                set(stat + 0x28, 100);
                set(stat + 0x18, values[i][k]);
                set(stat + 0x2c, values[i][k]);
                set(stat + 0x30, values[i][k]);
                set(stat + 0x34, values[i][k] + 1);
            }
        }
    }
    set(data.manager, at(data.blocks));
    set<uint32_t>(data.manager + 0x8, 0x6b8);
    set(data.bond + 0x17c, 70);
    set(data.bond + 0x188, 100);
    data.scriptStart = at(data.scripts);
    data.managerAt = at(data.manager);
    data.bondAt = at(data.bond);
}

void begin(const char *settings = nullptr) {
    fill();
    test::start(settings);
    test::put(values::entityArchetype, 0x20);
    test::put(values::archetypeModel, 0x60);
    test::put(menu::addresses::scriptMemory, &data.scriptStart);
    test::put(menu::addresses::scriptMemorySize, &data.scriptSize);
    test::put(menu::addresses::personStats, &data.managerAt);
    test::put(menu::addresses::relationship, &data.bondAt);
    test::frames(70); /* it looks for the records only now and then */
}

} // namespace

TEST(readsWhatTheConsoleHad) {
    begin();
    const AppRecord lucia = AppRecord::of(Who::Lucia);
    const AppRecord jason = AppRecord::of(Who::Jason);
    CHECK_EQUAL(lucia.level(Skill::Strength), 3);
    CHECK_EQUAL(lucia.level(Skill::Stamina), 4);
    CHECK_EQUAL(lucia.level(Skill::Focus), 2);
    CHECK_EQUAL(jason.level(Skill::Strength), 4);
    CHECK_EQUAL(jason.level(Skill::Focus), 3);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 90);
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Stamina), 93);
    CHECK_EQUAL(fitness::relationship(), 70);
}

TEST(aLevelStartsItsWeeksAgain) {
    begin();
    const AppRecord lucia = AppRecord::of(Who::Lucia);
    CHECK(lucia.setLevel(Skill::Stamina, 2));
    CHECK_EQUAL(numberAt(recordIn(0) + 0x20), 1);
    CHECK_EQUAL(numberAt(recordIn(0) + 0x24), 0);
    CHECK_EQUAL(numberAt(amounts[0] + 4), 0);
    CHECK_EQUAL(numberAt(amounts[0] + 12), 0);
    CHECK_EQUAL(numberAt(amounts[0]), clockNow - 9);
    CHECK(lucia.setLevel(Skill::Focus, 4));
    CHECK_EQUAL(numberAt(recordIn(0) + 0x30), 91); /* counted in another way */
    CHECK(!lucia.setLevel(Skill::Focus, 5));
    CHECK(!lucia.setLevel(Skill::Focus, 0));
    CHECK_EQUAL(numberAt(recordIn(1) + 0x20), 3);
    CHECK_EQUAL(numberAt(amounts[1] + 4), 10);
}

TEST(theThirdWeekRaisesTheLevel) {
    begin();
    const AppRecord lucia = AppRecord::of(Who::Lucia);
    CHECK(lucia.finishWeek(Skill::Strength));
    CHECK(lucia.finishWeek(Skill::Strength));
    CHECK_EQUAL(lucia.weeks(Skill::Strength), 2);
    CHECK_EQUAL(lucia.level(Skill::Strength), 3);
    CHECK(lucia.finishWeek(Skill::Strength));
    CHECK_EQUAL(lucia.level(Skill::Strength), 4);
    CHECK_EQUAL(lucia.weeks(Skill::Strength), 0);
    for (int32_t i = 0; i < 5; i++) {
        CHECK(lucia.finishWeek(Skill::Strength));
    }
    CHECK_EQUAL(lucia.level(Skill::Strength), 4);
    CHECK_EQUAL(lucia.weeks(Skill::Strength), 3);
    CHECK(!lucia.finishWeek(Skill::Focus));
}

TEST(theGameRaisesAPreparedLevel) {
    begin();
    uint8_t *const record = recordIn(0);
    uint8_t *const strength = addList(record + 0x50, 0x2400, {});
    uint8_t *const focus = addList(record + 0x60, 0x2600, std::vector<std::pair<int32_t, int32_t>>(11, {5, 8}));
    set(record + 0x30, 88);
    const AppRecord lucia = AppRecord::of(Who::Lucia);
    for (int32_t i = 0; i < 2; i++) { /* the second time changes nothing */
        CHECK(lucia.prepareLevel(Skill::Strength));
        CHECK_EQUAL(lucia.level(Skill::Strength), 3); /* left to the game */
        CHECK_EQUAL(lucia.weeks(Skill::Strength), 2);
        CHECK_EQUAL(numberAt(record + 0x18), 200);
        CHECK_EQUAL(numberAt(data.scripts + 0x2410), 1);
        CHECK_EQUAL(numberAt(strength), clockNow);
        CHECK_EQUAL(numberAt(strength + 4), 200);

        CHECK(lucia.prepareLevel(Skill::Focus)); /* its list is full */
        CHECK_EQUAL(lucia.level(Skill::Focus), 2);
        CHECK_EQUAL(numberAt(record + 0x30), 300);
        CHECK_EQUAL(numberAt(data.scripts + 0x2610), 11);
        CHECK_EQUAL(numberAt(focus + 84), 8 + 212);
    }
    const Memory before = data;
    CHECK(!lucia.prepareLevel(Skill::Stamina)); /* at the top */
    CHECK(!AppRecord::of(Who::Jason).prepareLevel(Skill::Focus)); /* no list */
    CHECK_EQUAL(std::memcmp(&before, &data, sizeof data), 0);

    test::openMenu();
    CHECK(test::choose("Fitness and relationship"));
    CHECK(test::choose("Next training levels up"));
    CHECK(test::game.help.find("strength, focus") != std::string::npos);
    CHECK_EQUAL(numberAt(times[0] + 24), clockNow - 60); /* no break before it */
}

TEST(theSwitchesChangeOnlyTheirTimes) {
    begin("fitness_keeps_training=1\nfitness_no_breaks=1\n");
    test::frames(70);
    for (const uint8_t *const list : times) {
        CHECK_EQUAL(numberAt(list), clockNow + (24 * hour));
        CHECK_EQUAL(numberAt(list + 8), clockNow + (40 * hour));
        CHECK_EQUAL(numberAt(list + 16), clockNow - 5);
        CHECK_EQUAL(numberAt(list + 24), clockNow - 60);
    }
}

TEST(findsThePersonByTheModel) {
    begin();
    std::swap(data.kinds[0], data.kinds[1]);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 95);
    set<uint64_t>(data.kinds[1] + 0x60, 5); /* who looks like somebody else is the one that is left */
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 95);
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Strength), 90);
    set<uint64_t>(data.kinds[0] + 0x60, 5);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), -1);
    CHECK(!fitness::setBody(Who::Lucia, Skill::Strength, 100));
}

TEST(setsABodyInBothPlaces) {
    begin();
    CHECK(fitness::setBody(Who::Jason, Skill::Focus, 80));
    for (const auto &stat : data.stats[1][2]) {
        CHECK_EQUAL(numberAt(stat + 0x18), 80);
        CHECK_EQUAL(numberAt(stat + 0x2c), 80);
        CHECK_EQUAL(numberAt(stat + 0x30), 80);
        CHECK_EQUAL(numberAt(stat + 0x34), 81);
    }
    CHECK(fitness::setBody(Who::Jason, Skill::Focus, 100));
    CHECK_EQUAL(numberAt(data.stats[1][2][0] + 0x34), 100);
    CHECK_EQUAL(numberAt(data.stats[0][2][0] + 0x18), 75);
    CHECK(!fitness::setBody(Who::Jason, Skill::Focus, 101));
}

TEST(theStoryCanHoldTheRelationship) {
    begin();
    CHECK(fitness::setRelationship(100));
    CHECK_EQUAL(numberAt(data.bond + 0x17c), 100);
    data.bond[0x191] = 1;
    CHECK(!fitness::setRelationship(20));
    CHECK_EQUAL(numberAt(data.bond + 0x17c), 100);
}

TEST(leavesUnexpectedMemoryAlone) {
    begin();
    set(recordIn(0) + 0x14, 9);
    set(data.stats[0][0][1] + 0x28, 6);
    set(data.bond + 0x188, 700);
    set(data.scripts + 0x2000 + 0x800 + 0x10, 500U); /* more times than there is room for */
    const Memory before = data;
    CHECK(!AppRecord::of(Who::Lucia));
    CHECK(!AppRecord::of(Who::Lucia).setLevel(Skill::Strength, 1));
    CHECK(!fitness::setBody(Who::Lucia, Skill::Strength, 10));
    CHECK(!fitness::setRelationship(5));
    AppRecord::of(Who::Jason).endBreaks();
    AppRecord::of(Who::Jason).keepTrainingOpen();
    CHECK_EQUAL(std::memcmp(&before, &data, sizeof data), 0);

    data.scriptSize = 0x100000000;
    CHECK(!AppRecord::of(Who::Jason));
    data.scriptStart = 0;
    data.managerAt = 0;
    data.bondAt = 0;
    CHECK(!AppRecord::of(Who::Jason));
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Focus), -1);
    CHECK_EQUAL(fitness::relationship(), -1);
}

TEST(findsARecordThatMoved) {
    begin();
    CHECK(AppRecord::of(Who::Jason));
    std::memmove(data.scripts + 0x300, data.scripts + 0x1a0, 0xa0);
    std::memset(data.scripts + 0x1a0, 0, 0xa0);
    test::frames(70);
    CHECK_EQUAL(AppRecord::of(Who::Jason).level(Skill::Focus), 3);
}

TEST(thePageShowsAndChangesThem) {
    begin();
    test::openMenu();
    CHECK(test::choose("Fitness and relationship"));
    CHECK(test::shows(">70%<"));
    CHECK(test::select("Relationship"));
    test::press(buttons::padRight);
    CHECK_EQUAL(fitness::relationship(), 70); /* not before Cross */
    test::press(buttons::cross);
    CHECK_EQUAL(fitness::relationship(), 75);
    CHECK(test::select("Focus level"));
    CHECK(test::shows(">Level 2<"));
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK_EQUAL(AppRecord::of(Who::Lucia).level(Skill::Focus), 3);
    CHECK_EQUAL(AppRecord::of(Who::Jason).level(Skill::Focus), 3);

    CHECK(test::choose("Max out Lucia and Jason"));
    for (const Who who : {Who::Lucia, Who::Jason}) {
        for (const Skill skill : {Skill::Strength, Skill::Stamina, Skill::Focus}) {
            CHECK_EQUAL(AppRecord::of(who).level(skill), 4);
            CHECK_EQUAL(fitness::bodyOf(who, skill), 100);
        }
    }
}

namespace {

/* The game's own numbers, as after a load or some time. */
void gameSetsBodies(int32_t value) {
    for (const Who who : {Who::Lucia, Who::Jason}) {
        for (const Skill skill : {Skill::Strength, Skill::Stamina, Skill::Focus}) {
            CHECK(fitness::setBody(who, skill, value));
        }
    }
}

} // namespace

TEST(aBodyStaysAsItWasSet) {
    begin();
    test::openMenu();
    CHECK(test::choose("Fitness and relationship"));
    CHECK(test::select("Strength"));
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 95);
    gameSetsBodies(40);
    test::frames(40);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 95);
    CHECK_EQUAL(numberAt(data.stats[0][0][1] + 0x18), 95);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Focus), 40); /* not set by the user */
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Strength), 40);

    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    begin(saved.c_str()); /* the game starts again */
    test::frames(40);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 95);
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Strength), 95); /* his own */

    test::openMenu();
    CHECK(test::choose("Fitness and relationship"));
    CHECK(test::choose("Leave them to the game again"));
    gameSetsBodies(40);
    test::frames(40);
    CHECK_EQUAL(fitness::bodyOf(Who::Lucia, Skill::Strength), 40);
}

TEST(aBodyIsOnlyKeptWhenWanted) {
    begin("fitness_keeps_body=0\n");
    test::openMenu();
    CHECK(test::choose("Fitness and relationship"));
    CHECK(test::choose("Max out Lucia and Jason"));
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Focus), 100);
    gameSetsBodies(40);
    test::frames(40);
    CHECK_EQUAL(fitness::bodyOf(Who::Jason, Skill::Focus), 40);
}

TEST(theGameIsToldOfALevel) {
    using Told = test::Recorded<menu::natives::fitnessLevelChanged>;
    begin();
    Told::use();
    CHECK(AppRecord::of(Who::Jason).setLevel(Skill::Focus, 4));
    CHECK_EQUAL(Told::count, 1);
    CHECK_EQUAL(static_cast<uint32_t>(Told::args[0].u), 0x25350e5cU);
    CHECK_EQUAL(static_cast<uint32_t>(Told::args[1].u), 0xe391e9e5U);
    CHECK_EQUAL(Told::args[2].i, 3);
    CHECK(AppRecord::of(Who::Jason).setLevel(Skill::Focus, 4)); /* it is that already */
    CHECK_EQUAL(Told::count, 1);
}

namespace {

struct Kept {
    uint32_t character;
    int32_t attribute;
    int32_t value;
};
std::vector<Kept> kept;
std::vector<std::pair<uint32_t, int32_t>> statistics;

} // namespace

TEST(aBodyIsKeptInTheStatisticsToo) {
    begin();
    CHECK(!fitness::keepBody(Who::Lucia, Skill::Focus, 80)); /* a game without those natives */
    kept.clear();
    statistics.clear();
    test::put(
        menu::natives::characterSetAttribute, +[](NativeContext *context) {
            kept.push_back({static_cast<uint32_t>(context->args[0].u), static_cast<int32_t>(context->args[1].i),
                            static_cast<int32_t>(context->args[2].i)});
        });
    test::put(
        menu::natives::statSet, +[](NativeContext *context) {
            const auto *const name = static_cast<const uint32_t *>(context->args[0].p);
            CHECK_EQUAL(name[2], 0xb3634b85U);
            CHECK_EQUAL(name[3], 0xffffffffU);
            statistics.emplace_back(name[1], static_cast<int32_t>(context->args[1].i));
        });
    CHECK(fitness::keepBody(Who::Lucia, Skill::Stamina, 65));
    CHECK_EQUAL(kept.size(), 2U);
    CHECK_EQUAL(kept[0].character, 0x2fe5af54U);
    CHECK_EQUAL(kept[0].attribute, 1);
    CHECK_EQUAL(kept[1].attribute, 31);
    CHECK_EQUAL(kept[1].value, 65);
    CHECK_EQUAL(statistics.size(), 2U);
    CHECK_EQUAL(statistics[0].first, 0xbce54899U);
    CHECK(fitness::keepBody(Who::Lucia, Skill::Focus, 80)); /* focus and the stamina in fights */
    CHECK_EQUAL(kept.size(), 6U);
    CHECK_EQUAL(kept[4].attribute, 3);
    CHECK_EQUAL(statistics.back().first, 0x3fcf821aU);
}

TEST(theRelationshipChangesInTheGamesWay) {
    begin();
    CHECK(!fitness::changeRelationship(90)); /* a game without those natives */
    set(data.bond + 0x188, 80);
    data.bond[0x191] = 1;
    test::put(
        menu::natives::relationshipSetMax, +[](NativeContext *context) { set(data.bond + 0x188, static_cast<int32_t>(context->args[0].i)); });
    test::put(
        menu::natives::relationshipSetMin, +[](NativeContext *context) { set(data.bond + 0x18c, static_cast<int32_t>(context->args[0].i)); });
    test::put(
        menu::natives::relationshipSetPoints, +[](NativeContext *context) {
            CHECK_EQUAL(data.bond[0x191], 0);
            CHECK(context->args[0].i <= numberAt(data.bond + 0x188));
            set(data.bond + 0x17c, static_cast<int32_t>(context->args[0].i));
        });
    using Tier = test::Recorded<menu::natives::relationshipSetTier>;
    Tier::use();
    test::openMenu();
    CHECK(test::choose("Fitness and relationship"));
    CHECK(test::select("Relationship"));
    for (int32_t i = 0; i < 6; i++) {
        test::press(buttons::padRight);
    }
    test::press(buttons::cross);
    CHECK_EQUAL(fitness::relationship(), 100);
    CHECK_EQUAL(numberAt(data.bond + 0x188), 80); /* the story's own again */
    CHECK_EQUAL(data.bond[0x191], 1);
    test::frames(15);
    CHECK_EQUAL(Tier::count, 1);
    CHECK_EQUAL(Tier::args[0].i, 3);
    CHECK_EQUAL(data.bond[0x191], 1);
}
