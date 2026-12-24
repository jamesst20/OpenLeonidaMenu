#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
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
    test::openMenu();
    CHECK(test::choose("Weapon Menu"));
    CHECK(test::choose("Fun guns"));
}

constexpr const char *anywhere = "Shoot anywhere (no-gun places too)";
constexpr const char *everybody = "Hurt protected people, vehicles";

} // namespace

TEST(shootsWhereGunsAreForbidden) {
    openFunGuns();
    CHECK(test::choose(anywhere));
    test::frames(16);
    CHECK(!isForbidden);
    CHECK(flags[0xd6] && flags[0x21] && !flags[0xc5]);
    isForbidden = true;
    test::frames(16);
    CHECK(!isForbidden);

    CHECK(test::choose(anywhere));
    test::frame();
    CHECK(isForbidden);
    CHECK(!flags[0xd6] && flags[0x21] && flags[0xc5]);
}

TEST(leavesTheRulesOfAPlaceBehind) {
    openFunGuns();
    CHECK(test::choose(anywhere));
    test::frames(16);
    interior = 0;
    CHECK(test::choose(anywhere));
    test::frame();
    CHECK(!isForbidden);
    CHECK(!flags[0xd6] && !flags[0xc5]);
}

TEST(leavesScenesAlone) {
    openFunGuns();
    hasControl = false;
    CHECK(test::choose(anywhere));
    test::frames(30);
    CHECK(isForbidden);
    CHECK(flags[0xc5]);
    CHECK(test::choose(anywhere));
}

TEST(takesProtectionAwayAndGivesItBack) {
    openFunGuns();
    CHECK(test::choose(everybody));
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

    CHECK(test::choose(everybody));
    test::frame();
    CHECK_EQUAL(proofs, 5);
    CHECK(!isVulnerable);
}
