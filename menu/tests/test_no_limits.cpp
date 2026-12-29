#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "weapon/no_limits.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <map>

/* Guns that work everywhere and on everybody. */

using namespace ol;

namespace {

using People = test::FakeEntities<2>;
using Health = test::Recorded<natives::entityHealth>;
using Shooting = test::Recorded<menu::natives::pedShooting>;

constexpr Vec3 cameraForward = {.y = 1.0F};

std::map<uint64_t, bool> flags;
bool isForbidden;
int32_t interior;
bool hasControl;

uint32_t proofs;
bool isVulnerable;
bool seesSomebody;
uint8_t places[2]; /* in the code of the game */

void openFunGuns() {
    test::start();
    Health::use();
    Health::result = 100;
    Shooting::use();
    flags = {{0xd6, false}, {0x21, true}, {0xc5, true}};
    isForbidden = true;
    interior = 7;
    hasControl = true;
    proofs = 5;
    isVulnerable = false;
    seesSomebody = false;
    test::put(
        menu::natives::pedFlag,
        +[](NativeContext *context) { context->result[0].u = flags[context->args[2].u] ? 1 : 0; });
    test::put(
        natives::pedSetFlag, +[](NativeContext *context) { flags[context->args[2].u] = context->args[3].u != 0; });
    test::put(
        menu::natives::pedWeaponsForbidden,
        +[](NativeContext *context) { context->result[0].u = isForbidden ? 1 : 0; });
    test::put(menu::natives::pedAllowWeapons, +[](NativeContext * /*context*/) { isForbidden = false; });
    test::put(menu::natives::pedForbidWeapons, +[](NativeContext * /*context*/) { isForbidden = true; });
    test::put(menu::natives::interiorAt, +[](NativeContext *context) { context->result[0].i = interior; });
    test::put(
        menu::natives::playerHasControl, +[](NativeContext *context) { context->result[0].u = hasControl ? 1 : 0; });
    test::put(
        menu::natives::entityVulnerable, +[](NativeContext *context) { context->result[0].u = isVulnerable ? 1 : 0; });
    test::put(
        menu::natives::entitySetVulnerable, +[](NativeContext *context) { isVulnerable = context->args[2].u != 0; });
    test::put(menu::natives::entityProofs, +[](NativeContext *context) { context->result[0].u = proofs; });
    test::put(
        menu::natives::entitySetProofs,
        +[](NativeContext *context) { proofs = static_cast<uint32_t>(context->args[2].u); });
    People::use(EntityKind::Person);
    People::set(0, fake::kindField, EntityKind::Person);
    test::put(values::entityKind, fake::kindField);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(addresses::cameraForward, &cameraForward);
    test::put(natives::rayStart, +[](NativeContext *context) { context->result[0].u = 1; });
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            const int32_t hit = seesSomebody ? 1 : 0;
            const Handle somebody = seesSomebody ? People::handle(0) : Handle{};
            std::memcpy(context->args[1].p, &hit, sizeof hit);
            std::memcpy(context->args[4].p, &somebody, sizeof somebody);
            context->result[0].u = 2;
        });
    test::put(menu::addresses::placeRules, &places[0]);
    test::put(menu::addresses::aimRules, &places[1]);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Fun guns"));
}

constexpr const char *anywhere = "Shoot anywhere (no-gun places too)";
constexpr const char *everybody = "Hurt protected people, vehicles";

} // namespace

TEST(shootsWhereGunsAreForbidden) {
    openFunGuns();
    CHECK(rows::choose(anywhere));
    test::frames(16);
    CHECK(!isForbidden);
    CHECK(flags[0xd6] && flags[0x21] && !flags[0xc5]);
    isForbidden = true;
    test::frames(16);
    CHECK(!isForbidden);

    CHECK(rows::choose(anywhere));
    test::frame();
    CHECK(isForbidden);
    CHECK(!flags[0xd6] && flags[0x21] && flags[0xc5]);
}

/* What the game does in a place with rules, for the player or for somebody else. */
TEST(liftsTheRulesOfAPlaceForThePlayerOnly) {
    struct Rules {
        const void *person;
        uint64_t unknown = 0;
        uint32_t forbidden[3] = {0x82c0ef77, 0x6f864145, 0x40e78};
    };
    struct Aim {
        uint64_t unknown = 0;
        const void *person;
    };
    openFunGuns();
    const auto &hooks = test::game.host.shared->codeHooks.requests;
    CHECK(hooks[0].state == CodeHookBox::State::Free);

    CHECK(rows::choose(anywhere));
    test::frame();
    CHECK(hooks[1].state == CodeHookBox::State::Asked);
    auto *const onRules = reinterpret_cast<CodeHook::Routine *>(hooks[0].routine);
    auto *const onAim = reinterpret_cast<CodeHook::Routine *>(hooks[1].routine);
    const auto lift = [&](Rules &rules) {
        Registers registers = {.r12 = reinterpret_cast<uint64_t>(rules.forbidden)};
        CHECK(onRules(registers) == CodeHook::Next::GoOn);
    };
    const auto mayAim = [&](const void *person) {
        const Aim aim = {.person = person};
        Registers registers = {.rdi = reinterpret_cast<uint64_t>(&aim)};
        return onAim(registers) == CodeHook::Next::Return;
    };

    Rules somebody = {.person = &places};
    lift(somebody);
    CHECK_EQUAL(somebody.forbidden[1], 0x6f864145U);
    CHECK(!mayAim(&places));
    Rules player = {.person = test::game.player};
    lift(player);
    CHECK_EQUAL(player.forbidden[0], 0x80000004U);
    CHECK_EQUAL(player.forbidden[1], 0U);
    CHECK_EQUAL(player.forbidden[2], 0U);
    CHECK(mayAim(test::game.player));

    CHECK(rows::choose(anywhere));
    Rules again = {.person = test::game.player};
    lift(again);
    CHECK_EQUAL(again.forbidden[2], 0x40e78U);
    CHECK(!mayAim(test::game.player));
}

TEST(leavesTheRulesOfAPlaceBehind) {
    openFunGuns();
    CHECK(rows::choose(anywhere));
    test::frames(16);
    interior = 0;
    CHECK(rows::choose(anywhere));
    test::frame();
    CHECK(!isForbidden);
    CHECK(!flags[0xd6] && !flags[0xc5]);
}

TEST(leavesScenesAlone) {
    openFunGuns();
    hasControl = false;
    CHECK(rows::choose(anywhere));
    test::frames(30);
    CHECK(isForbidden);
    CHECK(flags[0xc5]);
    CHECK(rows::choose(anywhere));
}

TEST(takesProtectionAwayAndGivesItBack) {
    openFunGuns();
    CHECK(rows::choose(everybody));
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(proofs, 5);
    seesSomebody = true;
    test::frame();
    CHECK_EQUAL(proofs, 0);
    CHECK(isVulnerable);
    proofs = 9; /* the game does it again */
    test::frame();
    CHECK_EQUAL(proofs, 0);

    CHECK(rows::choose(everybody));
    test::frame();
    CHECK_EQUAL(proofs, 5);
    CHECK(!isVulnerable);
}
