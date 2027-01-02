#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/tasks.hpp"
#include "vehicle/engine_sound_abi.hpp"
#include "vehicle/gearbox.hpp"
#include "vehicle/manual_gears.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

/* The pops of the engine when the player lets go of the accelerator. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<1>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Health = test::Recorded<natives::entityHealth>;
using Seat = test::Recorded<menu::natives::pedSeat>;

constexpr int32_t longPull = 90;
constexpr int32_t allPops = 220; /* more frames than the most pops take */

struct Engine {
    uint8_t unknown1[0x34];
    float revs; /* these are in radians per second */
    uint8_t unknown2[0x38];
    float most;
    float idle;
};
struct Data {
    uint8_t unknown[0xec];
    uint32_t engines;
    uint8_t firstEngine[8];
};
Engine engine;
Data data;

int gearsKind;
constexpr float ratios[] = {-4.0F, 4.0F, 2.5F, 1.8F, 1.4F, 1.15F, 1.0F};
struct Gears {
    const void *kind;
    uint8_t unknown1[0xad];
    uint8_t isElectric;
    uint8_t unknown2[2];
    const float *ratios;
};
Gears gears;
GearboxData box;
struct List {
    GearboxData *first;
    uint32_t size;
    uint32_t room;
    uint32_t used;
};
const List list = {.first = &box, .size = sizeof(GearboxData), .room = 1, .used = 1};
const List *const listPlace = &list;
uintptr_t taskLists[0x670 / sizeof(uintptr_t)];

void useCar() {
    constexpr size_t idField = 0x9c;
    const Engine *const first = &engine;
    Cars::use(EntityKind::Vehicle);
    Cars::set(0, idField, 1U);
    test::put(values::entityId, idField);
    engine = {.unknown1 = {}, .revs = 600.0F, .unknown2 = {}, .most = 700.0F, .idle = 80.0F};
    data = {.unknown = {}, .engines = 1, .firstEngine = {}};
    std::memcpy(data.firstEngine, &first, sizeof first);
    test::put(menu::values::vehicleEngines, offsetof(Data, engines));
    test::put(menu::addresses::vehicleSeal, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&data); });
    gears = {.kind = &gearsKind, .unknown1 = {}, .isElectric = 0, .unknown2 = {}, .ratios = ratios};
    box = {};
    box.owner = Cars::object(0);
    box.handling = reinterpret_cast<uintptr_t>(&gears);
    box.gears = 7;
    box.firstForwards = 1;
    box.highest = 6;
    box.gear = 3;
    box.wanted = 3;
    box.ratio = 10.0F;
    box.clutch = 1.0F;
    test::put(menu::addresses::gearboxList, static_cast<const void *>(&listPlace));
    test::put(menu::addresses::handlingGears, &gearsKind);
}

/* --- The sound of the engine, which makes the pops --- */

struct Playing {
    uintptr_t voice;
    uintptr_t unknown;
    uintptr_t sound;
};

struct Limits {
    float gap;
    float revs;
};
constexpr Limits ownLimits = {.gap = 0.1F, .revs = 0.6F};
constexpr uint32_t popAnswer = 0xc;
constexpr uint32_t engineThatPops = 0xaaaa0015;
constexpr uint32_t engineThatDoesNot = 0xaaaa0011;
uint32_t ownFlags;

alignas(8) uint8_t store[0x60];
alignas(8) uint8_t part[0xa0];
alignas(8) uint8_t sounds[0x240];
uint8_t *const engineSound = sounds + 0x20; /* the engine is not the first in it */
alignas(8) uint8_t audio[0x20];
uint8_t *audioPointer = audio;
alignas(8) uint8_t voice[0x80];
alignas(8) uint8_t state[0x550];
Playing playing;
int32_t popped;
std::vector<uint32_t> popTimes;

/* What the pops sound like: pieces with links to each other. */
constexpr uint32_t popSound = 3;
constexpr uint32_t linkBase = 1U << 20U;
struct [[gnu::packed]] Place {
    uint32_t name;
    uint32_t at;
    uint16_t block;
};
Place enginePlaces[8];
Place soundPlaces[32];
alignas(8) uint8_t pieces[0x400];
alignas(8) uint8_t soundPart[0xa0];
alignas(8) uint8_t soundStore[0x60];
uint8_t *storePointers[] = {store, soundStore};
constexpr size_t casesAt = 0x101; /* the game does not align them */
constexpr size_t numberAt = 0x270 + 21;
constexpr size_t limitAt = 0x301 + 25;
constexpr size_t pauseAt = 0x248 + 14;
uint16_t ownPause; /* milliseconds */
enum class Heard { Own, Loud, Crackle, Silence };
std::map<Heard, int32_t> heard;

uint32_t clockNow;
uint32_t lastHeard;
float soundRevs;

template <typename T> void put(uint8_t *to, size_t at, T value) {
    std::memcpy(to + at, &value, sizeof value);
}

template <typename T> T get(const uint8_t *from, size_t at) {
    T value;
    std::memcpy(&value, from + at, sizeof value);
    return value;
}

/* The reasons to pop, and what each plays: the third one is letting go. Then there are some more on the way. */
void usePieces() {
    constexpr uint32_t names[] = {0xf57e41c7, 0x5bbb19e3, 0xd09ae492, 0x4f40f76c, 0x5f6b9093};
    constexpr size_t play = 0x20;
    constexpr size_t set = 0x60;
    constexpr size_t either = 0x80;
    std::memset(pieces, 0, sizeof pieces);
    enginePlaces[popSound] = {.name = 1, .at = play, .block = 1};
    soundPlaces[1] = {.name = 2, .at = set, .block = 1};
    soundPlaces[2] = {.name = 3, .at = either, .block = 1};
    soundPlaces[3] = {.name = 4, .at = casesAt, .block = 1};
    pieces[play] = 6;
    put(pieces, play + 17, linkBase + 1);
    pieces[set] = 27;
    put(pieces, set + 2, linkBase + 2);
    pieces[either] = 28;
    put(pieces, either + 6, linkBase + 3);
    pieces[casesAt] = 37;
    for (uint32_t i = 0; i < 5; i++) {
        const uint32_t at = 0x180 + (i * 0x20);
        soundPlaces[10 + i] = {.name = 5, .at = at, .block = 1};
        pieces[at] = 54;
        put(pieces, at + 9, 0x56b9106cU);
        put(pieces, at + 22, names[i]);
        put(pieces, casesAt + 10 + (i * size_t{8}), linkBase + 10 + i);
        put(pieces, casesAt + 14 + (i * size_t{8}), linkBase + 25 + i);
    }
    constexpr uint8_t kinds[] = {6, 48, 27, 29, 30, 28};
    constexpr size_t linksAt[] = {17, 2, 2, 12, 2};
    for (uint32_t i = 0; i < 6; i++) {
        const uint32_t at = i == 5 ? 0x301 : 0x220 + (i * 0x28);
        soundPlaces[20 + i] = {.name = 6, .at = at, .block = 1};
        pieces[at] = kinds[i];
        if (i < 5) {
            put(pieces, at + linksAt[i], linkBase + 21 + i);
        }
    }
    put(pieces, casesAt + 14 + 16, linkBase + 20);
    pieces[0x220 + (3 * 0x28) + 1] = 3; /* the long form */
    pieces[0x301 + 1] = 3;
    put(pieces, 0x301 + 20, 0xefcd993dU);
    pieces[0x301 + 24] = 2;
    put(pieces, limitAt, 0.2F);
    put(pieces, pauseAt, ownPause);
    put(pieces, numberAt, 0xe326fbeaU);
    put(pieces, numberAt + 4, 0.5F);
    put(pieces, numberAt + 8, 0.5F);
    put(part, 0x18, static_cast<uint32_t>(sizeof sounds));
    put(part, 0x90, static_cast<uint32_t>(std::size(enginePlaces)));
    put(part, 0x98, enginePlaces);
    put(soundPart, 0x10, pieces);
    put(soundPart, 0x18, static_cast<uint32_t>(sizeof pieces));
    put(soundPart, 0x90, static_cast<uint32_t>(std::size(soundPlaces)));
    put(soundPart, 0x98, soundPlaces);
    put(soundStore, 0x58, soundPart);
}

/* The first number has to be below the chances of the vehicle, and the second one above the limit. */
Heard soundNow() {
    const auto middle = get<float>(pieces, numberAt + 4);
    const auto spread = get<float>(pieces, numberAt + 8);
    const auto limit = get<float>(pieces, limitAt);
    if (middle == 0.5F && spread == 0.5F && limit == 0.2F) {
        return Heard::Own;
    }
    if (middle + spread >= 0.0F) {
        return Heard::Silence;
    }
    return limit < 0.0F ? Heard::Loud : Heard::Crackle;
}

bool hasOwnLimits() {
    const auto now = get<Limits>(engineSound, 0x128);
    return now.gap == ownLimits.gap && now.revs == ownLimits.revs && soundNow() == Heard::Own &&
           get<uint16_t>(pieces, pauseAt) == ownPause && get<uint32_t>(engineSound, 4) == ownFlags;
}

void useSound() {
    std::memset(sounds, 0, sizeof sounds);
    std::memset(state, 0, sizeof state);
    put(engineSound, 0, menu::abi::DataKind::EngineSound);
    ownFlags = engineThatPops;
    put(engineSound, 4, ownFlags);
    put(engineSound, 0x128, ownLimits);
    put(engineSound, 0xa4, popSound);
    usePieces();
    put(part, 0x10, reinterpret_cast<uintptr_t>(sounds));
    put(store, 0x58, reinterpret_cast<uintptr_t>(part));
    put(voice, 0x40, reinterpret_cast<uintptr_t>(audio));
    put(voice, 0x68, reinterpret_cast<uintptr_t>(state));
    put(audio, 0, Cars::object(0));
    playing = {
        .voice = reinterpret_cast<uintptr_t>(voice), .unknown = 0, .sound = reinterpret_cast<uintptr_t>(engineSound)};
    clockNow = 1000;
    lastHeard = 0;
    popped = 0;
    popTimes.clear();
    heard.clear();
    test::put(menu::addresses::modelData, &storePointers);
    test::put(
        menu::addresses::vehicleData, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&audioPointer); });
    test::put(
        menu::addresses::vehicleSoundFind, +[](uintptr_t /*sounds*/, menu::abi::SoundSlot slot) {
            return reinterpret_cast<uintptr_t>(slot == menu::abi::SoundSlot::Engine ? &playing : nullptr);
        });
    test::put(menu::values::vehicleAudio, 0);
    test::put(menu::values::audioOwner, 0);
    test::put(menu::values::audioSounds, 0x10);
    test::put(menu::values::engineAudio, 0x40);
    test::put(menu::values::engineState, 0x68);
    test::put(menu::values::popTime, 0x208);
    test::put(menu::values::popGas, 0x210);
    test::put(menu::values::engineClock, 0x364);
    test::put(menu::values::popCharge, 0x3b0);
    test::put(menu::values::popDone, 0x460);
    test::put(menu::values::popLimits, 0x128);
    test::put(menu::values::popSound, 0xa4);
    test::put(menu::values::popFlags, 4);
}

void popAt(uint32_t now) {
    put(state, 0x208, now);
    popped++;
    popTimes.push_back(now);
    if (now - lastHeard >= get<uint16_t>(pieces, pauseAt)) {
        lastHeard = now;
        heard[soundNow()]++;
    } else {
        heard[Heard::Silence]++;
    }
}

/* As the game does it: one pop while the accelerator goes up, unless it did it already. Not every engine does. */
void updateSound(bool isGas) {
    clockNow += 33;
    const auto limits = get<Limits>(engineSound, 0x128);
    const auto before = get<float>(state, 0x210);
    const float now = isGas ? 1.0F : std::max(before - 0.335F, 0.0F);
    float charge = isGas ? 1.0F : std::max(get<float>(state, 0x3b0) - 0.0133F, 0.0F);
    soundRevs = isGas ? 1.0F : std::max(soundRevs - 0.015F, 0.0F);
    const float since = static_cast<float>(clockNow - get<uint32_t>(state, 0x208)) / 1000.0F;
    if (now < before && state[0x460] == 0 && charge > 0.1F && soundRevs >= limits.revs && since >= limits.gap) {
        state[0x460] = 1;
        charge -= 0.1F;
        if ((get<uint32_t>(engineSound, 4) & popAnswer) == 4) {
            popAt(clockNow);
        }
    } else if (isGas) {
        state[0x460] = 0;
    }
    put(state, 0x364, clockNow);
    put(state, 0x210, now);
    put(state, 0x3b0, charge);
}

void drive(int32_t frames, uint32_t buttons = 0) {
    for (int32_t i = 0; i < frames; i++) {
        updateSound((buttons & buttons::r2) != 0);
        test::frame(buttons);
    }
}

void start(const std::string &settings = "exhaust_pops=1\n", uint16_t pause = 500) {
    ownPause = pause;
    test::start(settings.c_str());
    useCar();
    useSound();
    PedVehicle::use();
    PedVehicle::result = Cars::handle(0).lo;
    Health::use();
    Health::result = 200;
    Seat::use();
    Seat::result = static_cast<uint32_t>(seats::driver);
    test::put(
        natives::entityVelocity, +[](NativeContext *context) {
            const Vec3 velocity = {.x = 20.0F}; /* it drives, or it would go to the first gear by itself */
            std::memcpy(context->result, &velocity, sizeof velocity);
        });
    test::putRest(needs<particleNeeds, Entity::velocityNeeds>);
    test::put(
        menu::addresses::personTasks, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(taskLists); });
    test::put(
        menu::addresses::taskFind,
        +[](uintptr_t /*first*/, uintptr_t /*second*/, TaskKind /*kind*/, bool /*inBoth*/) { return uintptr_t{0}; });
    test::frames(3);
}

void pull(int32_t frames) {
    drive(frames, buttons::r2);
}

/* Those since the last time. */
int32_t pops() {
    return std::exchange(popped, 0);
}

int32_t popsAfter(int32_t pullFrames) {
    pull(pullFrames);
    drive(allPops);
    return pops();
}

/* How often each number of pops came. */
std::map<int32_t, int32_t> countPops(int32_t pullFrames, int32_t times) {
    std::map<int32_t, int32_t> counted;
    for (int32_t i = 0; i < times; i++) {
        counted[popsAfter(pullFrames)]++;
    }
    return counted;
}

/* Milliseconds between the pops of one burst. */
std::vector<uint32_t> gapsWith(const std::string &settings) {
    start("exhaust_pops=1\nexhaust_pops_min=10\nexhaust_pops_max=10\n" + settings);
    CHECK_EQUAL(popsAfter(longPull), 10);
    std::vector<uint32_t> gaps;
    for (size_t i = 1; i < popTimes.size(); i++) {
        gaps.push_back(popTimes[i] - popTimes[i - 1]);
    }
    return gaps;
}

uint32_t sumOf(const std::vector<uint32_t> &gaps) {
    uint32_t sum = 0;
    for (const uint32_t gap : gaps) {
        sum += gap;
    }
    return sum;
}

constexpr const char *always = "exhaust_pops=1\nexhaust_pops_min=4\nexhaust_pops_max=4\n";

} // namespace

TEST(popsWhenThePlayerLetsGoOfTheAccelerator) {
    start();
    pull(longPull);
    CHECK_EQUAL(pops(), 0);
    drive(allPops);
    const int32_t some = pops();
    CHECK(some >= 2 && some <= 6);
    drive(allPops);
    CHECK_EQUAL(pops(), 0);
}

/* Without this feature the game makes one. */
TEST(popsAreASwitch) {
    start("");
    CHECK_EQUAL(popsAfter(longPull), 1);
    test::openMenu();
    CHECK(rows::choose("Pops and bangs"));
    test::press(test::openCombo);
    CHECK(popsAfter(longPull) >= 2);
}

TEST(enginesPopThatNeverDoByThemselves) {
    start("");
    ownFlags = engineThatDoesNot;
    put(engineSound, 4, ownFlags);
    CHECK_EQUAL(popsAfter(longPull), 0);
    test::openMenu();
    CHECK(rows::choose("Pops and bangs"));
    test::press(test::openCombo);
    CHECK(popsAfter(longPull) >= 2);
    CHECK(hasOwnLimits());
}

/* Each number comes as often as the others, however long the player held it. */
TEST(onlyChanceChoosesTheNumberOfPops) {
    for (const int32_t pullFrames : {1, longPull}) {
        start("exhaust_pops=1\nexhaust_pops_min=3\nexhaust_pops_max=6\n");
        const auto counted = countPops(pullFrames, 80);
        CHECK_EQUAL(counted.size(), 4U);
        CHECK_EQUAL(counted.begin()->first, 3);
        CHECK_EQUAL(counted.rbegin()->first, 6);
        for (const auto &[number, times] : counted) {
            CHECK(times >= 5);
        }
    }
}

TEST(popsOnlyComeFromTheChosenRevs) {
    const auto popsAt = [](const std::string &revs, float now) {
        start(always + revs);
        engine.revs = now;
        return popsAfter(longPull);
    };
    CHECK_EQUAL(popsAt("", 410.0F), 0); /* of 700, and 60 percent at first */
    CHECK_EQUAL(popsAt("", 430.0F), 4);
    CHECK_EQUAL(popsAt("exhaust_pops_revs=30\n", 220.0F), 4);
    CHECK_EQUAL(popsAt("exhaust_pops_revs=90\n", 600.0F), 0);
    CHECK_EQUAL(popsAt("exhaust_pops_revs=90\n", 640.0F), 4);
    CHECK_EQUAL(popsAt("exhaust_pops_revs=0\n", 80.0F), 4);
}

TEST(theRowShowsTheRevsOfThisVehicle) {
    start();
    drive(2);
    test::openMenu();
    CHECK(rows::select("From revs"));
    CHECK(test::shows("60% (4000 rpm)")); /* of 6685 */
}

TEST(chanceCanLeaveThePopsOut) {
    start(std::string(always) + "exhaust_pops_chance=50\n");
    const auto counted = countPops(5, 60);
    CHECK_EQUAL(counted.size(), 2U);
    CHECK(counted.at(0) >= 10 && counted.at(4) >= 10);
}

TEST(eachReasonIsASwitch) {
    start(std::string(always) + "exhaust_pops_let_go=0\n");
    CHECK_EQUAL(popsAfter(longPull), 0);
    for (const bool isOn : {true, false}) {
        start(std::string(always) + "manual_gears=1\nexhaust_pops_lower_gear=" + (isOn ? "1\n" : "0\n"));
        engine.revs = 400.0F;
        drive(2, buttons::padLeft);
        drive(allPops);
        CHECK_EQUAL(pops(), isOn ? 4 : 0);
    }
}

TEST(theSpeedAndTheRhythmSetTheGaps) {
    const auto slow = gapsWith("exhaust_pops_rhythm=1\nexhaust_pops_speed=0\n");
    const auto normal = gapsWith("exhaust_pops_rhythm=1\nexhaust_pops_speed=1\n");
    const auto fast = gapsWith("exhaust_pops_rhythm=1\nexhaust_pops_speed=2\n");
    const auto fastest = gapsWith("exhaust_pops_rhythm=1\nexhaust_pops_speed=3\n");
    CHECK(sumOf(slow) > sumOf(normal) && sumOf(normal) > sumOf(fast) && sumOf(fast) > sumOf(fastest));
    for (const auto &even : {slow, normal, fast, fastest}) {
        CHECK_EQUAL(*std::ranges::min_element(even), *std::ranges::max_element(even));
    }
    const auto random = gapsWith("exhaust_pops_rhythm=0\nexhaust_pops_speed=0\n");
    CHECK(*std::ranges::min_element(random) < *std::ranges::max_element(random));
    const auto slowing = gapsWith("exhaust_pops_rhythm=2\nexhaust_pops_speed=2\n");
    CHECK(std::ranges::is_sorted(slowing) && slowing.front() * 2 < slowing.back());
}

TEST(aPresetSetsTheSoundAndMyOwnComesBack) {
    start("exhaust_pops=1\nexhaust_pops_min=5\nexhaust_pops_max=5\n");
    test::openMenu();
    CHECK(rows::select("Preset"));
    for (int32_t i = 0; i < 4; i++) {
        test::press(buttons::padRight);
    }
    test::press(test::openCombo);
    const int32_t some = popsAfter(longPull);
    CHECK(some >= 8 && some <= 15);
    CHECK_EQUAL(heard[Heard::Loud], some);
    test::openMenu();
    CHECK(rows::select("Preset"));
    for (int32_t i = 0; i < 4; i++) {
        test::press(buttons::padLeft);
    }
    test::press(test::openCombo);
    CHECK_EQUAL(popsAfter(longPull), 5);
}

TEST(aChangedPresetIsMyOwn) {
    start("exhaust_pops=1\nexhaust_pops_preset=4\nexhaust_pops_own_min=1\nexhaust_pops_own_max=1\n");
    test::openMenu();
    CHECK(rows::select("Maximum pops"));
    for (int32_t i = 0; i < 7; i++) {
        test::press(buttons::padLeft);
    }
    CHECK(rows::select("Preset"));
    CHECK(test::shows("My own"));
    test::press(test::openCombo);
    CHECK_EQUAL(popsAfter(longPull), 8);
}

TEST(theFileKeepsMyOwnBesideAPreset) {
    start("exhaust_pops=1\nexhaust_pops_preset=1\nexhaust_pops_own_min=7\nexhaust_pops_own_max=7\n");
    test::openMenu();
    CHECK(rows::select("Preset"));
    test::press(buttons::padLeft);
    test::press(test::openCombo);
    CHECK_EQUAL(popsAfter(longPull), 7);
}

TEST(someCanBeTriedAtOnce) {
    start(std::string(always) + "exhaust_pops_revs=95\nexhaust_pops_chance=10\n");
    engine.revs = 100.0F;
    drive(2);
    test::openMenu();
    CHECK(rows::choose("Try it"));
    test::press(test::openCombo);
    drive(allPops);
    CHECK_EQUAL(pops(), 4);
    PedVehicle::result = 0;
    drive(2);
    test::openMenu();
    CHECK(rows::choose("Try it"));
    test::press(test::openCombo);
    drive(allPops);
    CHECK_EQUAL(pops(), 0);
}

TEST(theSameNumberTwiceIsExact) {
    start("exhaust_pops=1\nexhaust_pops_min=15\nexhaust_pops_max=15\n");
    CHECK_EQUAL(popsAfter(longPull), 15);
    start("exhaust_pops=1\nexhaust_pops_min=0\nexhaust_pops_max=0\n");
    CHECK_EQUAL(popsAfter(longPull), 0); /* not even that of the game */
}

TEST(theNumbersOfPopsStayInOrder) {
    start("exhaust_pops=1\nexhaust_pops_min=6\nexhaust_pops_max=6\n");
    test::openMenu();
    CHECK(rows::select("Minimum pops"));
    test::press(buttons::padRight);
    test::press(test::openCombo);
    CHECK_EQUAL(popsAfter(longPull), 7);
    test::openMenu();
    CHECK(rows::select("Maximum pops"));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    test::press(test::openCombo);
    CHECK_EQUAL(popsAfter(longPull), 5);
    start("exhaust_pops=1\nexhaust_pops_min=9\nexhaust_pops_max=4\n"); /* written by hand */
    CHECK_EQUAL(popsAfter(longPull), 9);
}

TEST(theAcceleratorEndsThePops) {
    start("exhaust_pops=1\nexhaust_pops_min=15\nexhaust_pops_max=15\n");
    pull(longPull);
    drive(20);
    const int32_t before = pops();
    CHECK(before > 0 && before < 15);
    pull(allPops);
    CHECK_EQUAL(pops(), 0);
}

TEST(popsEndWithTheDrive) {
    const auto popsWhen = [](auto change) {
        start("exhaust_pops=1\nexhaust_pops_min=15\nexhaust_pops_max=15\n");
        pull(longPull);
        change();
        drive(allPops);
        return pops();
    };
    CHECK_EQUAL(popsWhen([] {}), 15);
    CHECK_EQUAL(popsWhen([] { PedVehicle::result = 0; }), 0);
    CHECK_EQUAL(popsWhen([] { engine.revs = 0.0F; }), 0);
    CHECK_EQUAL(popsWhen([] { Seat::result = static_cast<uint32_t>(seats::passenger); }), 0);
}

TEST(electricVehiclesDoNotPop) {
    start();
    gears.isElectric = 1;
    CHECK_EQUAL(popsAfter(longPull), 1); /* a real one has no such engine */
}

TEST(theShareOfBangsChoosesTheSound) {
    const auto soundsWith = [](const char *bangs) {
        start(std::string("exhaust_pops=1\nexhaust_pops_min=15\nexhaust_pops_max=15\nexhaust_pops_bangs=") + bangs +
                  "\n",
              0);
        for (int32_t i = 0; i < 6; i++) {
            CHECK_EQUAL(popsAfter(5), 15);
            CHECK(hasOwnLimits()); /* also its own sound */
        }
        return heard;
    };
    CHECK_EQUAL(soundsWith("0")[Heard::Own], 90);
    CHECK_EQUAL(soundsWith("100")[Heard::Loud], 90);
    auto both = soundsWith("50");
    CHECK_EQUAL(both[Heard::Loud] + both[Heard::Crackle], 90);
    CHECK(both[Heard::Loud] >= 20 && both[Heard::Crackle] >= 20);
}

/* Some vehicles are silent for a while after each pop. */
TEST(onlyTheStandardSoundKeepsTheSilenceAfterAPop) {
    const auto silentWith = [](const char *bangs) {
        start(std::string("exhaust_pops=1\nexhaust_pops_min=15\nexhaust_pops_max=15\nexhaust_pops_bangs=") + bangs +
              "\n");
        CHECK_EQUAL(popsAfter(longPull), 15);
        CHECK(hasOwnLimits());
        return heard[Heard::Silence];
    };
    CHECK(silentWith("0") >= 8);
    CHECK_EQUAL(silentWith("50"), 0);
    CHECK_EQUAL(silentWith("100"), 0);
}

/* The sound is not made as the menu knows it, so it stays as it is. */
TEST(anUnknownSoundIsLeftAlone) {
    for (const size_t at : {size_t{0x20}, size_t{0x60}, size_t{0x80}, casesAt, size_t{0x1c0}, size_t{0x220},
                            size_t{0x301}, size_t{0x301 + 20}, size_t{0x301 + 24}, numberAt, numberAt + 7}) {
        start("exhaust_pops=1\nexhaust_pops_min=6\nexhaust_pops_max=6\nexhaust_pops_bangs=100\n", 0);
        pieces[at] ^= 0x55U;
        const Heard own = soundNow();
        CHECK_EQUAL(popsAfter(longPull), 6);
        CHECK_EQUAL(heard[own], 6);
    }
}

/* All vehicles with this engine share them. */
TEST(theEngineGetsItsLimitsBack) {
    const auto begin = [] {
        start("exhaust_pops=1\nexhaust_pops_min=15\nexhaust_pops_max=15\n");
        pull(longPull);
        CHECK(hasOwnLimits());
        drive(10);
        CHECK(!hasOwnLimits());
    };
    begin();
    drive(allPops);
    CHECK(hasOwnLimits());
    begin();
    pull(1);
    CHECK(hasOwnLimits());
    begin();
    PedVehicle::result = 0;
    drive(2);
    CHECK(hasOwnLimits());
    begin();
    playing = {};
    drive(2);
    CHECK(hasOwnLimits());
    begin();
    test::openMenu();
    CHECK(rows::choose("Pops and bangs"));
    drive(2);
    CHECK(hasOwnLimits());
}

TEST(anEngineThatRefusesGetsItsLimitsBack) {
    start("exhaust_pops=1\nexhaust_pops_min=5\nexhaust_pops_max=5\n");
    pull(longPull);
    for (int32_t i = 0; i < 60; i++) {
        clockNow += 33;
        put(state, 0x364, clockNow);
        test::frame(0);
    }
    CHECK(hasOwnLimits());
    drive(allPops);
    CHECK(pops() <= 1);
}

TEST(anUnknownEngineIsLeftAlone) {
    start("exhaust_pops=1\nexhaust_pops_min=5\nexhaust_pops_max=5\n");
    put(voice, 0x40, uintptr_t{0});
    CHECK_EQUAL(popsAfter(longPull), 1);
    CHECK(hasOwnLimits());
}

TEST(popsWhenThePlayerChangesToALowerGear) {
    const auto popsOfTap = [](uint32_t button, float revs) {
        start("manual_gears=1\nexhaust_pops=1\nexhaust_pops_min=4\nexhaust_pops_max=4\n");
        engine.revs = revs;
        drive(2, button);
        drive(allPops);
        return pops();
    };
    CHECK_EQUAL(popsOfTap(buttons::padLeft, 400.0F), 4);
    CHECK_EQUAL(popsOfTap(buttons::padRight, 400.0F), 0);
    CHECK_EQUAL(popsOfTap(buttons::padLeft, 100.0F), 0); /* hardly faster than idle */
    CHECK_EQUAL(popsOfTap(buttons::padLeft, 650.0F), 0); /* the gear is refused */

    start("manual_gears=1\nexhaust_pops=1\nexhaust_pops_min=4\nexhaust_pops_max=4\n");
    engine.revs = 400.0F;
    pull(10);
    drive(2, buttons::r2 | buttons::padLeft); /* with the accelerator held */
    pull(allPops);
    CHECK_EQUAL(pops(), 4);
}
