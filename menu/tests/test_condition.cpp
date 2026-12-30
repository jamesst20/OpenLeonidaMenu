#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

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

alignas(8) uint8_t inventory[0x400];
const void *const component[4] = {nullptr, nullptr, nullptr, inventory};

void openHunger(const char *settings, int32_t (*carriedOf)(const void *inventory, ItemId item)) {
    openPage("Hunger and thirst", settings);
    test::put(addresses::inventoryOf, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&component); });
    test::put(addresses::inventoryAmount, carriedOf);
    test::putRest(needs<Inventory::itemNeeds>);
}

int32_t nothing(const void * /*inventory*/, ItemId /*item*/) {
    return 0;
}

} // namespace

TEST(hungerDoesNothingByItself) {
    openHunger("hunger_minutes=10\nthirst_minutes=10\n", nothing);
    test::frames(6100);
    CHECK(test::shows("100%"));
    CHECK_EQUAL(SetHealth::count, 0);
}

TEST(hungerGrowsUntilSomethingIsEaten) {
    static int32_t carried;
    constexpr uint32_t apple = 0xf7680b7a;
    openHunger(
        "hunger_minutes=10\nthirst_minutes=10\n", +[](const void * /*inventory*/, ItemId item) -> int32_t {
            return static_cast<uint32_t>(item) == apple ? carried : 0;
        });
    carried = 3;
    CHECK(rows::choose("Lose health when empty"));
    test::frames(600); /* a minute of ten */
    CHECK(test::shows("90%"));
    carried = 2;
    test::frames(60);
    CHECK(test::shows("100%") || test::shows("99%"));
    CHECK(test::shows("89%"));

    test::frames(6000);
    CHECK(test::shows("0%"));
    CHECK(SetHealth::count > 0);
    CHECK_EQUAL(SetHealth::args[2].i, 96);
    CHECK(rows::choose("Lose health when empty"));
}

TEST(theBarsSetHungerAndThirst) {
    openHunger("hunger_on_screen=1\nhunger_minutes=240\nthirst_minutes=240\n", nothing);
    CHECK(rows::select("Food"));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    CHECK(test::shows("90%"));
    test::frames(10);
    CHECK(test::shows("90%"));
    CHECK(rows::select("Water"));
    test::press(buttons::padLeft);
    CHECK(test::shows("95%"));
}

TEST(thirstHasItsOwnTimeAndWarns) {
    openHunger("hunger_minutes=20\nthirst_minutes=10\nhunger_harm=10\nhunger_warning=50\nhunger_takes_health=1\n",
               nothing);
    test::frames(3060);
    CHECK_EQUAL(test::game.message, "You are thirsty.");
    CHECK(test::shows("49%"));
    CHECK(test::shows("75%") || test::shows("74%"));
    test::frames(3600);
    CHECK_EQUAL(test::game.message, "You are hungry.");
    CHECK_EQUAL(SetHealth::args[2].i, 80);
}

TEST(hungerAloneDoesNotKill) {
    openHunger("hunger_minutes=10\nthirst_minutes=10\nhunger_harm=20\nhunger_takes_health=1\n", nothing);
    Health::result = 30;
    test::frames(6100);
    CHECK(SetHealth::count > 0);
    CHECK_EQUAL(SetHealth::args[2].i, 20);
}
