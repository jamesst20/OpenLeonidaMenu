#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_road.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <utility>
#include <vector>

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
    CHECK(rows::choose("Player"));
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
    CHECK(rows::choose("God mode"));
    CHECK(Invincible::count > 0);
    CHECK_EQUAL(Invincible::args[0].u, fake::player.lo);
    CHECK_EQUAL(Invincible::args[2].u, 1);
    CHECK_EQUAL(DamageScale::args[3].f, 0.0F);

    CHECK(rows::choose("God mode"));
    CHECK_EQUAL(Invincible::args[2].u, 0);
    CHECK_EQUAL(DamageScale::args[3].f, 1.0F);
    const int32_t count = Invincible::count;
    test::frames(40);
    CHECK_EQUAL(Invincible::count, count);
}

/* Jason and Lucia: who is played, who is the partner, and each time one of them was made invincible or not. */
Handle playedInTest;
Handle partnerInTest;
struct Protected {
    Handle who;
    bool on;
};
std::vector<Protected> protections;

void answer(NativeContext *context, const Handle &who) {
    std::memcpy(context->result, &who, sizeof who);
}

void addPartner() {
    FakeStreet::use();
    playedInTest = fake::player;
    partnerInTest = FakeStreet::addPerson(fake::playerPosition + Vec3{.x = 2.0F}).handle();
    protections.clear();
    test::put(menu::natives::partnerPed, +[](NativeContext *context) { answer(context, partnerInTest); });
    test::put(natives::playerHandle, +[](NativeContext *context) { answer(context, playedInTest); });
    test::put(
        natives::entityInvincible, +[](NativeContext *context) {
            protections.push_back(
                {.who = {.lo = context->args[0].u, .hi = context->args[1].u}, .on = context->args[2].u != 0});
        });
}

TEST(godModeForThePartnerIsASwitchOfItsOwn) {
    openSelf();
    addPartner();
    CHECK(rows::choose("God mode for my partner"));
    CHECK(!protections.empty());
    for (const Protected &one : protections) {
        CHECK(one.who == partnerInTest && one.on); /* and not the player */
    }

    CHECK(rows::choose("God mode for my partner"));
    CHECK(protections.back().who == partnerInTest && !protections.back().on);
    const size_t count = protections.size();
    test::frames(40);
    CHECK_EQUAL(protections.size(), count);
}

TEST(bothKeepGodModeWhenThePlayerChangesToThePartner) {
    test::start("god_mode=1\ngod_mode_partner=1\n");
    test::putRest(needs<Entity::invincibleNeeds, Person::healthNeeds>);
    DamageScale::use();
    addPartner();
    test::frames(40);
    CHECK(!protections.empty());
    const size_t count = protections.size();
    std::swap(playedInTest, partnerInTest);
    test::frames(40);
    CHECK(protections.size() > count);
    for (const Protected &one : protections) {
        CHECK(one.on); /* each has it from the other switch now */
    }
}

TEST(healsToTheMaximum) {
    openSelf();
    CHECK(rows::choose("Full heal"));
    CHECK_EQUAL(SetHealth::args[2].u, 200);
}

TEST(setsAPartOfTheHealth) {
    using Health = test::Recorded<natives::entityHealth>;
    openSelf();
    Health::use();
    Health::result = 100;
    CHECK(rows::choose("Body condition"));
    CHECK(rows::select("Health"));
    test::frames(2);
    CHECK(test::shows("50%") || test::shows("50 %"));
    test::press(buttons::padRight);
    CHECK_EQUAL(SetHealth::args[2].u, 110);
}

TEST(keepsTheBodyThinEveryFrame) {
    openSelf();
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Toughness"));
    test::frame();
    CHECK_EQUAL(Thickness::count, 0);
    CHECK(rows::choose("Thin body"));
    const int32_t count = Thickness::count;
    test::frames(10);
    CHECK_EQUAL(Thickness::count, count + 10);
    CHECK_EQUAL(Thickness::args[2].f, 0.05F);
    CHECK_EQUAL(Thickness::args[3].u, 1);

    CHECK(rows::choose("Thin body"));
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
    CHECK(rows::choose("Toughness"));
    CHECK(rows::choose("Infinite focus"));
    test::frame();
    CHECK_EQUAL(SetFocus::args[2].i, 1);
    CHECK_EQUAL(SetFocus::args[3].f, 0.75F);
    CHECK(rows::choose("Infinite focus"));
}

TEST(lendsFocusToOtherModels) {
    using Health = test::Recorded<natives::entityHealth>;
    using StopMeter = test::Recorded<menu::natives::pedStopMeter>;
    using MeterActive = test::Recorded<menu::natives::pedMeterActive>;
    static Meters others;
    alignas(8) static uint8_t given[2][0xc0];
    openSelf();
    Health::use();
    Health::result = 100;
    StopMeter::use();
    MeterActive::use();
    SetFocus::use();
    others = {};
    fake::playerObject[0x9c] = personNumber;
    test::put(values::entityId, 0x9c);
    test::put(menu::values::meterState, 0xb9);
    test::put(menu::addresses::pedMeters, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&others); });
    test::put(
        menu::natives::pedGiveMeter, +[](NativeContext *context) {
            const auto place = context->args[3].u;
            given[place][0x78] = static_cast<uint8_t>(context->args[2].u);
            given[place][0xb9] = 1;
            constexpr float full = 20.0F;
            std::memcpy(&given[place][0x50], &full, sizeof full);
            std::memcpy(&given[place][0x54], &full, sizeof full);
            others.all[place] = given[place];
        });
    CHECK(rows::choose("Toughness"));
    CHECK(rows::choose("Focus with any character"));
    test::frames(60); /* the game first has to know the body */
    CHECK_EQUAL(given[0][0x78], 2);
    CHECK_EQUAL(given[1][0x78], 9);
    CHECK_EQUAL(StopMeter::count, 0);

    /* It is empty at first, so it gets filled once. */
    test::frames(3);
    CHECK_EQUAL(SetFocus::count, 1);
    CHECK_EQUAL(SetFocus::args[2].i, 0);
    CHECK_EQUAL(SetFocus::args[3].f, 1.0F);

    given[0][0xb9] = 3;
    MeterActive::result = 1;
    CHECK(rows::choose("Focus with any character"));
    test::frame();
    CHECK_EQUAL(StopMeter::count, 2);
    CHECK_EQUAL(given[0][0xb9] & 1, 0);
    CHECK_EQUAL(given[1][0xb9] & 1, 0);

    CHECK(rows::choose("Focus with any character"));
    test::frame();
    CHECK_EQUAL(given[0][0xb9] & 1, 1);
    CHECK(rows::choose("Focus with any character"));
}

TEST(leavesTheFocusOfAMainCharacterAlone) {
    using Health = test::Recorded<natives::entityHealth>;
    using GiveMeter = test::Recorded<menu::natives::pedGiveMeter>;
    using StopMeter = test::Recorded<menu::natives::pedStopMeter>;
    alignas(8) static uint8_t own[2][0xc0];
    static const Meters all = {.unknown = {}, .all = {own[0], own[1]}};
    openSelf();
    Health::use();
    Health::result = 100;
    GiveMeter::use();
    StopMeter::use();
    own[0][0x78] = 2;
    own[1][0x78] = 9;
    fake::playerObject[0x9c] = personNumber;
    test::put(values::entityId, 0x9c);
    test::put(menu::values::meterState, 0xb9);
    test::put(menu::addresses::pedMeters, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&all); });
    CHECK(rows::choose("Toughness"));
    CHECK(rows::choose("Focus with any character"));
    test::frame();
    own[0][0xb9] = own[1][0xb9] = 1; /* the game does this a bit after the player gets the body */
    test::frames(60);
    CHECK(rows::choose("Focus with any character"));
    test::frame();
    CHECK_EQUAL(GiveMeter::count, 0);
    CHECK_EQUAL(StopMeter::count, 0);
    CHECK_EQUAL(own[0][0xb9], 1);
    CHECK_EQUAL(own[1][0xb9], 1);
}

TEST(staysCrouchedUntilSwitchedOff) {
    using Health = test::Recorded<natives::entityHealth>;
    struct Movement {
        uint32_t isCrouched;
        uint32_t wait;
        const void *task;
        uint32_t count;
        const void *signals;
    };
    static Movement movement;
    alignas(8) static uint8_t task[8];
    openSelf();
    Health::use();
    Health::result = 100;
    movement = {.isCrouched = 0, .wait = 7, .task = task, .count = 1, .signals = task};
    task[0] = 0;
    fake::playerObject[0x9c] = personNumber;
    test::put(values::entityId, 0x9c);
    test::put(menu::values::movementCrouched, offsetof(Movement, isCrouched));
    test::put(menu::values::movementWait, offsetof(Movement, wait));
    test::put(menu::values::movementTask, offsetof(Movement, task));
    test::put(menu::values::movementSignals, offsetof(Movement, count));
    test::put(menu::values::movementTaskEnds, 0);
    test::put(
        menu::addresses::pedMovement, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&movement); });
    test::put(
        menu::addresses::pedSignalCrouch, +[](uint32_t count, uintptr_t signals, bool *on) {
            CHECK_EQUAL(count, 1);
            CHECK(signals == reinterpret_cast<uintptr_t>(movement.signals));
            movement.isCrouched = *on ? 1 : 0;
        });
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Toughness"));
    CHECK(rows::choose("Stay crouched"));
    test::frame();
    CHECK_EQUAL(movement.isCrouched, 1);
    CHECK_EQUAL(task[0], 1);
    movement.isCrouched = 0;
    test::frame();
    CHECK_EQUAL(movement.isCrouched, 1);
    CHECK(rows::choose("Stay crouched"));
    test::frame();
    CHECK_EQUAL(movement.isCrouched, 0);
}

TEST(makesTheStepsAsQuietAsChosen) {
    struct Presence {
        float heard;
        float noise;
    };
    static Presence presence;
    openSelf();
    presence = {.heard = 20, .noise = 20};
    fake::playerObject[0x9c] = personNumber;
    test::put(values::entityId, 0x9c);
    test::put(menu::values::presenceHeard, offsetof(Presence, heard));
    test::put(menu::values::presenceNoise, offsetof(Presence, noise));
    test::put(
        menu::addresses::pedPresence, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&presence); });
    CHECK(rows::choose("Police & stealth"));
    test::frame();
    CHECK_EQUAL(presence.heard, 20.0F);

    CHECK(rows::select("Noise of my steps"));
    for (int32_t i = 0; i < 5; ++i) {
        test::press(buttons::padLeft);
    }
    CHECK_EQUAL(presence.heard, 10.0F);
    presence.heard = 3; /* it only just started to grow */
    test::frame();
    CHECK_EQUAL(presence.heard, 3.0F);
    CHECK_EQUAL(presence.noise, 20.0F);

    for (int32_t i = 0; i < 5; ++i) {
        test::press(buttons::padRight);
    }
    presence.heard = 20;
    test::frame();
    CHECK_EQUAL(presence.heard, 20.0F);
}

TEST(walksLikeTheOtherCharacter) {
    using WalkStyle = test::Recorded<menu::natives::pedWalkStyle>;
    using Health = test::Recorded<natives::entityHealth>;
    static uint64_t model[16]; /* of the player */
    const uint64_t *const archetype = model;
    model[0] = 0x6b13b6b43f959856;
    openSelf();
    Health::use();
    Health::result = 100;
    WalkStyle::use();
    std::memcpy(fake::playerObject + 0x20, &archetype, sizeof archetype);
    test::put(values::entityArchetype, 0x20);
    test::put(values::archetypeModel, 0);
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Toughness"));
    CHECK_EQUAL(WalkStyle::count, 0);
    CHECK(rows::choose("Walk like the other character"));
    test::frame();
    CHECK_EQUAL(WalkStyle::args[2].u, 0x080b4e9b);
    test::frames(240);
    CHECK_EQUAL(WalkStyle::count, 3);

    model[0] = 1; /* somebody else has a walk of their own */
    test::frame();
    CHECK_EQUAL(WalkStyle::args[2].u, 0);
    const int32_t walks = WalkStyle::count;
    test::frames(240);
    CHECK_EQUAL(WalkStyle::count, walks);
    CHECK(rows::choose("Walk like the other character"));
}

TEST(keepsTheChosenSweatUntilItIsUnlocked) {
    openSelf();
    SetSweat::use();
    CHECK(rows::choose("Body condition"));
    CHECK(rows::choose("Lock sweat"));
    CHECK(rows::select("Sweat"));
    test::press(buttons::padRight);
    CHECK_EQUAL(SetSweat::args[2].f, 0.1F);
    CHECK(rows::choose("Lock sweat"));
    CHECK_EQUAL(SetSweat::args[2].f, -1.0F);
}
