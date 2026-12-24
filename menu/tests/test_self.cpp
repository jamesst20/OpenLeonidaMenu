#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

using Invincible = test::Recorded<natives::entityInvincible>;
using DamageScale = test::Recorded<natives::pedDamageScale>;
using MaxHealth = test::Recorded<natives::pedMaxHealth>;
using SetHealth = test::Recorded<natives::entitySetHealth>;
using Thickness = test::Recorded<menu::natives::pedThickness>;
using SetFocus = test::Recorded<menu::natives::pedSetFocus>;
using SetSweat = test::Recorded<menu::natives::pedSetSweat>;

void openSelf() {
    test::start();
    Invincible::use();
    DamageScale::use();
    MaxHealth::use();
    SetHealth::use();
    Thickness::use();
    MaxHealth::result = 200;
    test::putRest(needs<Entity::invincibleNeeds, Person::healthNeeds>);
    test::openMenu();
    CHECK(test::choose("Self Menu"));
}

/* Somebody whose second meter is the one for focus. */
struct Meters {
    uint8_t unknown[0x70];
    const void *all[2];
};

constexpr uint8_t personNumber = 5;

alignas(8) uint8_t otherMeter[0x80];
alignas(8) uint8_t focusMeter[0x80];
const Meters meters = {.unknown = {}, .all = {otherMeter, focusMeter}};

uintptr_t metersOf(uint32_t number) {
    return number == personNumber ? reinterpret_cast<uintptr_t>(&meters) : 0;
}

} // namespace

TEST(godModeAppliesAndLifts) {
    openSelf();
    CHECK(test::choose("God mode"));
    CHECK(Invincible::count > 0);
    CHECK_EQUAL(Invincible::args[0].u, fake::player.lo);
    CHECK_EQUAL(Invincible::args[2].u, 1);
    CHECK_EQUAL(DamageScale::args[3].f, 0.0F);

    CHECK(test::choose("God mode"));
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK_EQUAL(DamageScale::args[3].f, 1.0F);
    const int32_t count = Invincible::count;
    test::frames(40);
    CHECK_EQUAL(Invincible::count, count);
}

TEST(healsToTheMaximum) {
    openSelf();
    CHECK(test::choose("Full heal"));
    CHECK_EQUAL(SetHealth::args[2].u, 200);
}

TEST(setsAPartOfTheHealth) {
    openSelf();
    CHECK(test::choose("Health & body"));
    CHECK(test::select("Health (%)"));
    test::press(buttons::padRight);
    CHECK(test::choose("Set health"));
    CHECK_EQUAL(SetHealth::args[2].u, 110);
}

TEST(keepsTheBodyThinEveryFrame) {
    openSelf();
    CHECK(test::choose("Abilities"));
    CHECK(test::choose("Body, look, sound"));
    test::frame();
    CHECK_EQUAL(Thickness::count, 0);
    CHECK(test::choose("Thin body (squeeze through gaps)"));
    const int32_t count = Thickness::count;
    test::frames(10);
    CHECK_EQUAL(Thickness::count, count + 10);
    CHECK_EQUAL(Thickness::args[2].f, 0.05F);
    CHECK_EQUAL(Thickness::args[3].u, 1);

    CHECK(test::choose("Thin body (squeeze through gaps)"));
    test::frame();
    CHECK_EQUAL(Thickness::args[2].f, 0.0F);
    CHECK_EQUAL(Thickness::args[3].u, 0);
}

TEST(fillsTheFocusAsFarAsThePersonCan) {
    constexpr float full = 15.0F;
    constexpr float scale = 20.0F;
    openSelf();
    SetFocus::use();
    fake::playerObject[0x9c] = personNumber;
    focusMeter[0x78] = 2;
    std::memcpy(&focusMeter[0x50], &full, sizeof full);
    std::memcpy(&focusMeter[0x54], &scale, sizeof scale);
    test::put(values::entityId, 0x9c);
    test::put(menu::addresses::pedMeters, metersOf);
    CHECK(test::choose("Health & body"));
    CHECK(test::choose("Infinite focus"));
    test::frame();
    CHECK_EQUAL(SetFocus::args[2].i, 1);
    CHECK_EQUAL(SetFocus::args[3].f, 0.75F);
    CHECK(test::choose("Infinite focus"));
}

TEST(keepsTheChosenSweatUntilItIsUnlocked) {
    openSelf();
    SetSweat::use();
    CHECK(test::choose("Health & body"));
    CHECK(test::select("Sweat (%)"));
    test::press(buttons::padRight);
    CHECK_EQUAL(SetSweat::args[2].f, 0.1F);
    CHECK(test::choose("Lock sweat"));
    CHECK_EQUAL(SetSweat::args[2].f, -1.0F);
}
