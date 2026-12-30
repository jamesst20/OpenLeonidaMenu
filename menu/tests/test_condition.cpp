#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* What the menu does to the condition of the player: fire, water, wounds and hunger. */

using namespace ol;

namespace {

using DamageScale = test::Recorded<natives::pedDamageScale>;
using Burning = test::Recorded<menu::natives::entityBurning>;
using Burn = test::Recorded<menu::natives::entityBurn>;
using StopBurning = test::Recorded<menu::natives::entityStopBurning>;
using Swimming = test::Recorded<menu::natives::pedSwimming>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Health = test::Recorded<natives::entityHealth>;
using MaxHealth = test::Recorded<natives::pedMaxHealth>;
using SetHealth = test::Recorded<natives::entitySetHealth>;
using Wet = test::Recorded<menu::natives::pedWet>;
using WetHeight = test::Recorded<menu::natives::pedWetHeight>;
using Dry = test::Recorded<menu::natives::pedDry>;
using Mark = test::Recorded<menu::natives::pedMark>;

/* The game's hash table of wounds: two buckets, with two of them in the second one. */
struct MarkSet {
    uint32_t name;
    const void *set;
    const MarkSet *next;
};

struct MarkTable {
    const MarkSet *const *buckets;
    uint32_t count;
};

constexpr MarkSet bruise = {.name = 0x22, .set = nullptr, .next = nullptr};
constexpr MarkSet cut = {.name = 0x11, .set = nullptr, .next = &bruise};
constexpr const MarkSet *buckets[] = {nullptr, &cut};
constexpr MarkTable markTable = {.buckets = buckets, .count = 2};

void openPage(const char *page, const char *settings = nullptr) {
    test::start(settings);
    DamageScale::use();
    Burning::use();
    Burn::use();
    StopBurning::use();
    Swimming::use();
    PedVehicle::use();
    Health::use();
    MaxHealth::use();
    SetHealth::use();
    Wet::use();
    WetHeight::use();
    Dry::use();
    Mark::use();
    test::put(menu::addresses::pedMarkSets, &markTable);
    test::put(natives::frameTime, +[](NativeContext *context) { context->result[0].f = 0.1F; });
    Health::result = 100;
    MaxHealth::result = 200;
    test::openMenu();
    CHECK(rows::choose("Player"));
    CHECK(rows::choose(page));
}

} // namespace

TEST(burnsWithoutHarmButNotInACar) {
    openPage("Wet, wounded, on fire");
    CHECK(rows::choose("On fire, without harm"));
    CHECK_EQUAL(Burn::count, 1);
    CHECK_EQUAL(DamageScale::args[2].u, 8);
    CHECK_EQUAL(DamageScale::args[3].f, 1.0F); /* or they would not catch fire */

    Burning::result = 1;
    test::frames(20);
    CHECK_EQUAL(Burn::count, 1);
    CHECK_EQUAL(DamageScale::args[3].f, 0.0F);
    test::put(
        natives::pedVehicle, +[](NativeContext *context) {
            context->result[0].u = fake::player.lo; /* anything that is there */
            context->result[1].u = fake::player.hi;
        });
    test::frames(20);
    CHECK_EQUAL(Burn::count, 1);
    CHECK(StopBurning::count > 0);

    PedVehicle::use();
    CHECK(rows::choose("On fire, without harm"));
    CHECK_EQUAL(DamageScale::args[3].f, 1.0F);
    Burning::result = 0;
}

TEST(keepsClothesWetUntilTheyShouldDry) {
    openPage("Wet, wounded, on fire");
    CHECK(rows::select("Wet clothes"));
    test::press(buttons::padRight);
    CHECK_EQUAL(WetHeight::args[2].f, 0.5F);
    const int32_t before = Wet::count;
    test::frames(120);
    CHECK_EQUAL(Wet::count, before + 2);
    CHECK_EQUAL(Dry::count, 0);
    test::press(buttons::padLeft);
    CHECK_EQUAL(Dry::count, 1);
}

TEST(putsWoundsFromTheGameOnThePlayer) {
    openPage("Wet, wounded, on fire");
    CHECK(rows::select("Kind (X puts it on)"));
    test::press(buttons::cross);
    CHECK_EQUAL(Mark::args[2].u, cut.name);
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK_EQUAL(Mark::args[2].u, bruise.name);
    test::press(buttons::padRight); /* there are no more */
    test::press(buttons::cross);
    CHECK_EQUAL(Mark::args[2].u, bruise.name);
}

namespace {

constexpr uint32_t hour = 3600;
constexpr uint32_t now = 1000 * hour;
constexpr uint32_t mealLasts = 28 * hour;
constexpr uint32_t sleepLasts = 48 * hour;

/* What the scripts know about one character: when they last ate and slept. */
class FakeCharacter {
  public:
    void make(uint32_t owner, uint32_t stats, bool isPlayed) {
        *this = {};
        object_[0x0c / 4] = owner;
        object_[0x14 / 4] = stats;
        object_[0x5c / 4] = isPlayed ? 0 : 4;
        object_[0x60 / 4] = now;
        point(object_ + (0x50 / 4), data_);
        data_[0x08 / 4] = owner;
        point(data_ + (0x70 / 4), list_);
        point(list_ + (0x08 / 4), times_);
        list_[0x10 / 4] = 2;
        times_[0x08 / 4] = 2;
        sleep() = now;
        times_[(0x28 / 4) + 1] = 8;
        meal() = now;
        times_[(0x30 / 4) + 1] = 9;
    }

    uint32_t &sleep() { return times_[0x28 / 4]; }
    uint32_t &meal() { return times_[0x30 / 4]; }

  private:
    static void point(uint32_t *place, const void *target) { std::memcpy(place, &target, sizeof target); }

    alignas(16) uint32_t object_[0x90 / 4];
    alignas(16) uint32_t data_[0x100 / 4];
    alignas(16) uint32_t list_[0x20 / 4];
    alignas(16) uint32_t times_[0x40 / 4];
};

struct ScriptPart {
    const void *start;
    uint64_t unknown[6];
    uint64_t size;
};

alignas(16) FakeCharacter characters[0x100];
FakeCharacter &jason = characters[1];
FakeCharacter &lucia = characters[2];
const ScriptPart scriptPart = {.start = characters, .unknown = {}, .size = sizeof characters};

void openHunger() {
    jason.make(0x072b3ff4, 0x25350e5c, true);
    lucia.make(0xd058819f, 0xb3634b85, false);
    openPage("Hunger and tiredness");
    test::put(menu::addresses::fitnessMemory, &scriptPart);
    test::frames(2);
}

} // namespace

TEST(showsTheHungerOfTheGameAndChangesNothing) {
    openHunger();
    jason.meal() = now - (mealLasts / 4);
    jason.sleep() = now - (sleepLasts / 2);
    test::frames(60);
    CHECK(test::shows("75%"));
    CHECK(test::shows("50%"));
    CHECK_EQUAL(jason.meal(), now - (mealLasts / 4));
    CHECK_EQUAL(SetHealth::count, 0);
    jason.meal() = now - (2 * mealLasts);
    test::frames(2);
    CHECK(test::shows("0%"));
}

TEST(theBarsSetWhenTheyLastAteAndSlept) {
    openHunger();
    CHECK(rows::select("Food"));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK_EQUAL(jason.meal(), now - (mealLasts / 10));
    test::frames(10);
    CHECK(test::shows("90%"));
    CHECK(rows::select("Rest"));
    test::press(buttons::padLeft);
    CHECK_EQUAL(jason.sleep(), now - (sleepLasts / 20));
    CHECK_EQUAL(lucia.meal(), now);
}

TEST(neverHungryKeepsBothCharactersFed) {
    openHunger();
    CHECK(rows::choose("Never hungry"));
    jason.meal() = now - mealLasts;
    lucia.meal() = now - mealLasts;
    jason.sleep() = now - sleepLasts;
    test::frames(31);
    CHECK_EQUAL(jason.meal(), now);
    CHECK_EQUAL(lucia.meal(), now);
    CHECK_EQUAL(jason.sleep(), now - sleepLasts);
    CHECK(rows::choose("Never tired"));
    test::frames(31);
    CHECK_EQUAL(jason.sleep(), now);
}
