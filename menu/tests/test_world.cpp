#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "world/water_abi.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <limits>
#include <map>

using namespace ol;

namespace {

using TimeSet = test::Recorded<natives::timeSet>;
using TimeAdd = test::Recorded<natives::timeAdd>;
using TimeSpeed = test::Recorded<natives::timeSpeed>;
using WeatherSet = test::Recorded<natives::weatherSet>;
using WeatherClear = test::Recorded<natives::weatherClear>;
using TrafficDensity = test::Recorded<menu::natives::trafficDensity>;

constexpr int32_t halfPastTwo[3] = {14, 30, 0};

void openWorld(const char *page) {
    test::start();
    TimeSet::use();
    TimeAdd::use();
    TimeSpeed::use();
    WeatherSet::use();
    WeatherClear::use();
    TrafficDensity::use();
    test::put(addresses::clock, halfPastTwo);
    test::openMenu();
    CHECK(rows::choose("World"));
    CHECK(rows::choose(page));
}

} // namespace

TEST(changesTheTime) {
    openWorld("Time & slow motion");
    CHECK(test::shows("14"));
    CHECK(rows::select("Hour"));
    test::press(buttons::padRight);
    CHECK_EQUAL(TimeSet::args[0].u, 15);
    CHECK_EQUAL(TimeSet::args[1].u, 30);
}

TEST(stopsAndStartsTheClock) {
    openWorld("Time & slow motion");
    CHECK(rows::choose("Freeze time"));
    CHECK_EQUAL(TimeSpeed::args[0].u, std::numeric_limits<int32_t>::max());
    CHECK(rows::choose("Freeze time"));
    test::frame();
    CHECK_EQUAL(TimeSpeed::args[0].u, 5000);
    const int32_t count = TimeSpeed::count;
    test::frames(100);
    CHECK_EQUAL(TimeSpeed::count, count);
}

TEST(goesBackToTheNaturalWeather) {
    openWorld("Weather");
    CHECK(rows::choose("Natural weather"));
    CHECK_EQUAL(WeatherClear::count, 1);
    CHECK_EQUAL(WeatherSet::count, 0);
}

/* --- The density ----------------------------------------------------------------------------- */

namespace {

using PeopleDensity = test::Recorded<menu::natives::peopleDensity>;
using StreetPeopleDensity = test::Recorded<menu::natives::streetPeopleDensity>;
using ScenarioDensity = test::Recorded<menu::natives::scenarioDensity>;
using PeopleFill = test::Recorded<menu::natives::peopleFill>;
using TrafficFill = test::Recorded<menu::natives::trafficFill>;

float trafficScale;

/* The most people, among the other limits of the game. */
struct {
    int32_t others[23];
    int32_t people;
} limitTable;

struct {
    uint8_t unknown[0x20];
    void *table;
} limits;

const void *limitsPointer = &limits;

void openStreets(const char *page) {
    trafficScale = 1.0F;
    limitTable.people = 300;
    limits.table = &limitTable;
    openWorld(page);
    PeopleDensity::use();
    StreetPeopleDensity::use();
    ScenarioDensity::use();
    PeopleFill::use();
    TrafficFill::use();
    test::put(menu::addresses::trafficScale, &trafficScale);
    test::put(menu::addresses::gameLimits, &limitsPointer);
}

} // namespace

TEST(thinsOutTheTrafficInEveryFrame) {
    openStreets("Traffic & people");
    test::frame();
    CHECK_EQUAL(TrafficDensity::count, 0);
    CHECK(rows::select("Amount of traffic"));
    test::press(buttons::padLeft);
    CHECK_EQUAL(TrafficDensity::args[0].f, 0.8F);
    const int32_t count = TrafficDensity::count;
    test::frames(2);
    CHECK_EQUAL(TrafficDensity::count, count + 2);
    CHECK_EQUAL(trafficScale, 1.0F);
    test::press(buttons::padRight);
}

TEST(addsTraffic) {
    openStreets("Traffic & people");
    CHECK(rows::select("Amount of traffic"));
    const int32_t count = TrafficDensity::count;
    test::press(buttons::padRight);
    CHECK_EQUAL(trafficScale, 1.2F);
    CHECK_EQUAL(TrafficDensity::count, count);
    test::press(buttons::padLeft);
    CHECK_EQUAL(trafficScale, 1.0F);
}

TEST(packsTheStreets) {
    openStreets("Traffic & people");
    test::press(buttons::circle);
    CHECK(rows::choose("Packed streets"));
    test::frames(2);
    CHECK_EQUAL(trafficScale, 3.0F);
    CHECK_EQUAL(PeopleFill::count, 1);
    CHECK_EQUAL(TrafficFill::count, 1);
    CHECK(rows::choose("Packed streets"));
    CHECK_EQUAL(trafficScale, 1.0F);
    CHECK_EQUAL(PeopleFill::count, 1);
}

TEST(thinsOutThePeople) {
    openStreets("Traffic & people");
    test::press(buttons::circle);
    CHECK(rows::select("Amount of people"));
    CHECK_EQUAL(PeopleDensity::count, 0);
    test::press(buttons::padLeft);
    CHECK_EQUAL(PeopleDensity::args[0].f, 0.8F);
    CHECK_EQUAL(StreetPeopleDensity::args[0].f, 0.8F);
    CHECK_EQUAL(ScenarioDensity::args[0].f, 0.8F);
    CHECK_EQUAL(trafficScale, 1.0F);
    test::press(buttons::padRight);
    const int32_t count = PeopleDensity::count;
    test::frame();
    CHECK_EQUAL(PeopleDensity::count, count);
}

TEST(raisesTheLimitForPeople) {
    openStreets("Traffic & people");
    test::press(buttons::circle);
    CHECK(rows::select("Amount of people"));
    test::press(buttons::padRight);
    CHECK_EQUAL(limitTable.people, 360);
    CHECK_EQUAL(PeopleDensity::args[0].f, 1.2F);
    CHECK_EQUAL(StreetPeopleDensity::count, 0);
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK_EQUAL(limitTable.people, 480);
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(limitTable.people, 300);
}

TEST(leavesALimitItDoesNotKnow) {
    openStreets("Traffic & people");
    limitTable.people = 5000;
    test::frame();
    CHECK_EQUAL(limitTable.people, 5000);
    limits.table = nullptr;
    test::frame();
}

TEST(undoesWhatTheLastMenuLeft) {
    openStreets("Traffic & people");
    trafficScale = 3.0F;
    limitTable.people = 480;
    test::frame();
    CHECK_EQUAL(trafficScale, 1.0F);
    CHECK_EQUAL(limitTable.people, 300);
}

/* --- The real time --------------------------------------------------------------------------- */

namespace {

/* 23:30 in UTC. */
void lateEvening(NativeContext *context) {
    constexpr int32_t parts[] = {2026, 12, 23, 23, 30, 15};
    for (int32_t i = 0; i < 6; i++) {
        *static_cast<int32_t *>(context->args[i].p) = parts[i];
    }
}

} // namespace

TEST(followsTheRealTime) {
    constexpr int32_t aCheck = 60; /* frames */
    static int32_t clock[3];
    clock[0] = 12;
    clock[1] = 0;
    test::start("real_time=1\ntime_zone=2");
    TimeSet::use();
    TimeSpeed::use();
    test::put(menu::natives::realTime, lateEvening);
    test::put(addresses::clock, clock);
    test::frames(aCheck);
    CHECK_EQUAL(TimeSet::args[0].i, 1);
    CHECK_EQUAL(TimeSet::args[1].i, 30);
    CHECK_EQUAL(TimeSpeed::args[0].i, 60000);

    clock[0] = 1; /* near enough, on both sides */
    TimeSet::count = 0;
    for (const int32_t minute : {29, 30, 31}) {
        clock[1] = minute;
        test::frames(aCheck);
    }
    CHECK_EQUAL(TimeSet::count, 0);
}

TEST(stopsFollowingWhenThePlayerPicksATime) {
    constexpr int32_t aCheck = 60; /* frames */
    static int32_t clock[3];
    test::start("real_time=1");
    TimeSet::use();
    TimeAdd::use();
    TimeSpeed::use();
    test::put(menu::natives::realTime, lateEvening);
    test::put(addresses::clock, clock);
    test::openMenu();
    CHECK(rows::choose("World"));
    CHECK(rows::choose("Time & slow motion"));
    CHECK(rows::choose("Noon 12:00"));
    CHECK_EQUAL(TimeSet::args[0].i, 12);
    TimeSet::count = 0;
    test::frames(aCheck);
    CHECK_EQUAL(TimeSet::count, 0);
}

/* --- Wet ground ------------------------------------------------------------------------------ */

TEST(soaksTheGroundAndLetsItDry) {
    using WetnessSet = test::Recorded<menu::natives::wetnessSet>;
    using WetnessClear = test::Recorded<menu::natives::wetnessClear>;
    using PuddlesSet = test::Recorded<menu::natives::puddlesSet>;
    using PuddlesClear = test::Recorded<menu::natives::puddlesClear>;
    static float puddles;
    static float wish;
    static float shown;
    puddles = shown = 0.1F;
    wish = -0.01F;
    test::start("wet_ground=3");
    test::put(menu::addresses::puddles, &puddles);
    test::put(menu::addresses::puddlesWish, &wish);
    test::put(menu::addresses::shownWetness, &shown);
    WetnessSet::use();
    WetnessClear::use();
    PuddlesSet::use();
    PuddlesClear::use();
    test::openMenu();
    CHECK_EQUAL(shown, 0.65F);
    puddles = wish = 0.65F; /* what the natives do */
    CHECK(rows::choose("World"));
    CHECK(rows::choose("Weather"));
    CHECK(rows::select("Ground"));
    test::press(buttons::padRight);
    CHECK_EQUAL(shown, 1.0F);
    CHECK_EQUAL(WetnessSet::args[0].f, 1.0F);
    CHECK_EQUAL(PuddlesSet::args[0].f, 1.0F);
    CHECK_EQUAL(WetnessClear::count, 0);

    test::press(buttons::padRight); /* around to the natural one */
    test::frame();
    CHECK_EQUAL(WetnessClear::count, 1);
    CHECK_EQUAL(PuddlesClear::count, 1);
    CHECK_EQUAL(puddles, 0.1F);
    CHECK_EQUAL(shown, 0.1F);
}

/* --- Wind ------------------------------------------------------------------------------------ */

TEST(makesWindAndLeavesItToTheWeatherAgain) {
    using WindSet = test::Recorded<menu::natives::windSet>;
    openWorld("Weather");
    WindSet::use();
    CHECK(rows::select("Wind"));
    test::press(buttons::padRight);
    CHECK_EQUAL(WindSet::args[0].f, -1.0F); /* calm */
    test::press(buttons::padRight);
    CHECK_EQUAL(WindSet::args[0].f, 6.0F);
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(WindSet::args[0].f, -1.0F);
    const int32_t count = WindSet::count;
    test::frames(100);
    CHECK_EQUAL(WindSet::count, count);
}

/* --- What belongs to each weather -------------------------------------------------------------- */

namespace {

struct FakeWeathers {
    struct Record {
        uint32_t name;
        uint32_t unknown[4];
        uint32_t wind;
        uint32_t unknown2[4];
        const uint8_t *clouds;
        uint64_t unknown3;
    };
    static_assert(sizeof(Record) == 0x38);

    static constexpr uint32_t light = 0x7aaf1f63;
    static constexpr uint32_t noClouds = 0x5cef9fea;

    static inline Record records[2];
    static inline const Record *table = records;
    static inline int32_t count = 2;
    static inline uint8_t sets[2][0x170];
    static inline const uint8_t *setsPointer = sets[0];
    static inline int32_t setCount = 2;

    static void use() {
        constexpr uint32_t usualClouds = 0xa5285968;
        __builtin_memcpy(sets[0], &usualClouds, sizeof usualClouds);
        __builtin_memcpy(sets[1], &noClouds, sizeof noClouds);
        records[0] = {.name = 1, .unknown = {}, .wind = 11, .unknown2 = {}, .clouds = sets[0], .unknown3 = 0};
        records[1] = {.name = 2, .unknown = {}, .wind = 12, .unknown2 = {}, .clouds = sets[0], .unknown3 = 0};
        test::put(menu::addresses::weathers, &table);
        test::put(menu::addresses::weatherCount, &count);
        test::put(menu::addresses::cloudSets, &setsPointer);
        test::put(menu::addresses::cloudSetCount, &setCount);
    }
};

} // namespace

TEST(changesTheCloudsOfEveryWeather) {
    openWorld("Weather");
    FakeWeathers::use();
    test::frame();
    CHECK(FakeWeathers::records[1].clouds == FakeWeathers::sets[0]);
    CHECK(rows::select("Kind of clouds"));
    test::press(buttons::padRight);
    test::frame();
    for (const auto &record : FakeWeathers::records) {
        CHECK(record.clouds == FakeWeathers::sets[1]);
    }
    CHECK_EQUAL(FakeWeathers::records[0].wind, 11U);

    test::press(buttons::padLeft);
    test::frame();
    for (const auto &record : FakeWeathers::records) {
        CHECK(record.clouds == FakeWeathers::sets[0]);
    }
}

TEST(changesTheWindOfEveryWeather) {
    openWorld("Weather");
    FakeWeathers::use();
    test::Recorded<menu::natives::windSet>::use();
    CHECK(rows::select("Wind"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    test::frame();
    CHECK_EQUAL(FakeWeathers::records[0].wind, FakeWeathers::light);
    CHECK_EQUAL(FakeWeathers::records[1].wind, FakeWeathers::light);

    /* The game loads its table again. */
    FakeWeathers::use();
    test::frames(30);
    CHECK_EQUAL(FakeWeathers::records[1].wind, FakeWeathers::light);

    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    test::frame();
    CHECK_EQUAL(FakeWeathers::records[0].wind, 11U);
    CHECK_EQUAL(FakeWeathers::records[1].wind, 12U);
}

/* --- Water ----------------------------------------------------------------------------------- */

namespace {

constexpr uint32_t borrowedChange = 0x45c49d82;
constexpr uint32_t calm = 0xf6a16eb2;
constexpr uint32_t light = 0x7aaf1f63;

struct FakeWater {
    struct Number {
        uint32_t id;
        float value;
        float unknown;
    };

    struct Change {
        uint32_t capacity;
        uint32_t count;
        Number *numbers;
    };

    struct NamedChange {
        uint64_t name;
        const Change *change;
    };

    struct Table {
        const NamedChange *names;
        uint16_t count;
    };

    static inline Number numbers[8];
    static inline const Change change = {.capacity = 9, .count = 8, .numbers = numbers};
    static inline const NamedChange names[] = {{.name = borrowedChange, .change = &change}};
    static inline Table table = {.names = names, .count = 1};
    static inline uint64_t shown;
    static inline std::map<uint32_t, uint64_t> places;

    static uint64_t add(uint32_t name, bool /*again*/, float /*strength*/) {
        const uint64_t place = places.emplace(name, 1ULL << places.size()).first->second;
        shown |= place;
        return place;
    }

    static bool shows(uint32_t name) { return (shown & places[name]) != 0; }

    static void use() {
        shown = 0;
        places.clear();
        for (uint32_t i = 0; i < 8; i++) {
            numbers[i] = {.id = 0x225 + i, .value = 1.0F, .unknown = 2.0F};
        }
        test::put(menu::addresses::pictureChanges, &table);
        test::put(menu::addresses::pictureChangeAdd, add);
        test::put(menu::addresses::pictureChangesShown, &shown);
        test::put(menu::values::pictureWater, 0x509);
    }
};

struct FakeDarkness {
    static constexpr uint32_t name = 0x68ce9624;

    static inline FakeWater::Number numbers[7];
    static inline const FakeWater::Change change = {.capacity = 9, .count = 7, .numbers = numbers};
    static inline const FakeWater::NamedChange names[] = {{.name = name, .change = &change}};
    static inline FakeWater::Table table = {.names = names, .count = 1};

    static void use() {
        FakeWater::use();
        for (uint32_t i = 0; i < 7; i++) {
            numbers[i] = {.id = 0x400 + i, .value = 1.0F, .unknown = 0.0F};
        }
        test::put(menu::addresses::pictureChanges, &table);
        test::put(menu::values::pictureGlow, 0x2c);
        test::put(menu::values::pictureLamps, 0x122);
        test::put(menu::values::pictureLights, 0xf4);
    }

    /* -1 when it is not set. */
    static float valueOf(uint32_t id) {
        for (const FakeWater::Number &number : numbers) {
            if (number.id == id) {
                return number.value;
            }
        }
        return -1.0F;
    }
};

} // namespace

TEST(changesTheWaves) {
    openWorld("Water");
    FakeWater::use();
    test::frame();
    CHECK_EQUAL(FakeWater::shown, 0U);
    CHECK(rows::select("Waves"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK(FakeWater::shows(light));
    CHECK(!FakeWater::shows(calm));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(FakeWater::shown, 0U);
}

TEST(colorsTheWaterAndPutsTheNumbersBack) {
    openWorld("Water");
    FakeWater::use();
    CHECK(rows::select("Water colour"));
    test::press(buttons::padRight);
    CHECK(FakeWater::shows(borrowedChange));
    CHECK_EQUAL(FakeWater::numbers[0].id, 0x509U);
    CHECK_EQUAL(FakeWater::numbers[3].id, 0x50cU);
    CHECK_EQUAL(FakeWater::numbers[6].id, 0x50fU);
    test::press(buttons::padRight);
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(FakeWater::shown, 0U);
    CHECK_EQUAL(FakeWater::numbers[0].id, 0x225U);
    CHECK_EQUAL(FakeWater::numbers[7].id, 0x22cU);
    CHECK_EQUAL(FakeWater::numbers[7].unknown, 2.0F);
}

TEST(hidesTheWaterOfAnEarlierMenu) {
    test::start();
    FakeWater::use();
    FakeWater::numbers[0] = {.id = 0x509, .value = 1.0F, .unknown = 0.0F};
    FakeWater::add(borrowedChange, true, 1.0F);
    test::frame();
    CHECK_EQUAL(FakeWater::shown, 0U);
    CHECK_EQUAL(FakeWater::numbers[0].value, 0.0F);
}

TEST(raisesTheWaterAndLowersItAgain) {
    using WaterHeight = test::Recorded<menu::natives::waterHeight>;
    openWorld("Water");
    WaterHeight::use();
    CHECK(rows::select("Water level"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK_EQUAL(WaterHeight::args[0].f, 2.0F);
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(WaterHeight::args[0].f, 0.0F);
    const int32_t count = WaterHeight::count;
    test::frames(100);
    CHECK_EQUAL(WaterHeight::count, count);
}

TEST(pushesTheWaterAwayInEveryFrame) {
    static int32_t pushes;
    static float spread;
    static float strength;
    pushes = 0;
    openWorld("Water");
    test::put(
        menu::addresses::waterPush, +[](const menu::abi::WaterPush *request) {
            pushes++;
            spread = request->spread;
            strength = request->strength;
        });
    test::frame();
    CHECK_EQUAL(pushes, 0);
    CHECK(rows::choose("Water force field"));
    pushes = 0;
    test::frames(3);
    CHECK_EQUAL(pushes, 3);
    CHECK_EQUAL(spread, 5.0F);
    CHECK(strength < 0.0F);
    CHECK(rows::choose("Water force field"));
    pushes = 0;
    test::frames(3);
    CHECK_EQUAL(pushes, 0);
}

TEST(showsOneKindOfFogAtATime) {
    constexpr uint32_t denseFog = 0x97f0ee9f;
    constexpr uint32_t seaFog = 0x4d71a6c0;
    openWorld("Weather");
    FakeWater::use();
    test::frame();
    CHECK_EQUAL(FakeWater::shown, 0U);
    CHECK(rows::select("Fog & haze"));
    test::press(buttons::padRight);
    CHECK(FakeWater::shows(denseFog));
    test::press(buttons::padRight);
    CHECK(FakeWater::shows(seaFog));
    CHECK(!FakeWater::shows(denseFog));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(FakeWater::shown, 0U);
}

TEST(clearsTheFogOfAnEarlierMenu) {
    constexpr uint32_t smog = 0x21b4a78a;
    test::start();
    FakeWater::use();
    FakeWater::add(smog, true, 1.0F);
    test::frame();
    CHECK_EQUAL(FakeWater::shown, 0U);
}

TEST(turnsTheLightsOfTheCityOff) {
    using LampsOut = test::Recorded<menu::natives::lampsOut>;
    test::start();
    LampsOut::use();
    FakeDarkness::use();
    test::openMenu();
    CHECK(rows::choose("World"));
    test::frames(120);
    CHECK_EQUAL(LampsOut::count, 0);
    CHECK_EQUAL(FakeWater::shown, 0U);
    CHECK(rows::select("Blackout"));
    test::press(buttons::padRight);
    CHECK_EQUAL(LampsOut::args[0].u, 1);
    CHECK(FakeWater::shows(FakeDarkness::name));
    CHECK_EQUAL(FakeDarkness::valueOf(0x122), 0.0F);
    CHECK_EQUAL(FakeDarkness::valueOf(0x31), 0.0F);
    CHECK_EQUAL(FakeDarkness::valueOf(0xf4), -1.0F);
    const int32_t before = LampsOut::count;
    test::frames(120);
    CHECK_EQUAL(LampsOut::count, before + 2);
    test::press(buttons::padRight);
    CHECK_EQUAL(FakeDarkness::valueOf(0xf4), 0.0F);
    test::press(buttons::padRight);
    CHECK_EQUAL(LampsOut::args[0].u, 0);
    CHECK_EQUAL(FakeWater::shown, 0U);
    CHECK_EQUAL(FakeDarkness::valueOf(0x122), -1.0F);
    CHECK_EQUAL(FakeDarkness::numbers[6].id, 0x406U);
}
