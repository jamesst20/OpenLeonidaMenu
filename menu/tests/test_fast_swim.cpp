#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstdint>

/* Fast swim: the menu changes the speed by which the game moves the player. */

using namespace ol;

namespace {

using Move = test::Recorded<natives::entityMove>;
using Swimming = test::Recorded<menu::natives::pedSwimming>;

struct Water {
    uint8_t unknown[0x18];
    float surface;
};

/* What the game keeps about how somebody moves right now. */
struct Motion {
    uint8_t unknown[0x8];
    uintptr_t person;
    uint8_t unknown2[0x610 - 0x10];
    Vec3 velocity;
    uint8_t unknown3[0x820 - 0x610 - sizeof(Vec3)];
    Vec3 ground;
};

struct Movement {
    uint8_t unknown[0x14];
    int32_t state;
    int32_t nextState;
};

constexpr Vec3 own = {.x = 1.0F, .y = -2.0F, .z = 0.5F};

uint8_t place; /* in the code of the game */
Motion motion;
Movement movement;
Water water;

CodeHookBox::Request &request() {
    return test::game.host.shared->codeHooks.requests[0];
}

Vec3 velocityOf(const void *person, const Vec3 &wanted = own) {
    constexpr uintptr_t mark = 1; /* the game keeps something else in the lowest bits */
    motion.person = reinterpret_cast<uintptr_t>(person) | mark;
    motion.velocity = wanted;
    Registers registers = {.r13 = reinterpret_cast<uint64_t>(&motion)};
    CHECK(reinterpret_cast<CodeHook::Routine *>(request().routine)(registers) == CodeHook::Next::GoOn);
    return motion.velocity;
}

void openSwimming() {
    test::start();
    motion = {};
    movement = {};
    Move::use();
    Swimming::use();
    Swimming::result = 1;
    water.surface = fake::playerPosition.z;
    test::put(natives::rayResult, +[](NativeContext *context) { context->result[0].u = 2; }); /* nothing in the way */
    test::put(
        natives::entityVelocity, +[](NativeContext *context) { __builtin_memcpy(context->result, &own, sizeof own); });
    test::putRest(needs<Entity::moveNeeds>);
    test::put(values::entityId, 0);
    test::put(menu::addresses::entityWater, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&water); });
    test::put(
        menu::addresses::pedMovement, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&movement); });
    test::put(menu::addresses::personMoves, &place);
    test::openMenu();
    CHECK(rows::choose("Player"));
}

void chooseTwice() {
    CHECK(rows::select("Fast swim"));
    test::press(buttons::padRight);
}

} // namespace

TEST(swimsFasterWithTheGamesOwnVelocity) {
    openSwimming();
    CHECK(request().state == CodeHookBox::State::Free);
    chooseTwice();
    test::frame();
    CHECK(request().state == CodeHookBox::State::Asked);
    request().state = CodeHookBox::State::Installed;
    Move::count = 0;
    test::frame();
    CHECK_EQUAL(Move::count, 0);

    const Vec3 afloat = velocityOf(test::game.player);
    CHECK_EQUAL(afloat.x, 2.0F);
    CHECK_EQUAL(afloat.y, -4.0F);
    CHECK_EQUAL(afloat.z, 0.5F);
    CHECK_EQUAL(velocityOf(&place).x, 1.0F);

    water.surface += 5.0F;
    test::frame();
    CHECK_EQUAL(velocityOf(test::game.player).z, 1.0F);

    motion.ground = {.x = 1.0F}; /* carried by something */
    CHECK_EQUAL(velocityOf(test::game.player).x, 1.0F);
    CHECK_EQUAL(velocityOf(test::game.player).y, -4.0F);
    motion.ground = {};
    CHECK_EQUAL(velocityOf(test::game.player, {.x = 10.0F}).x, 15.0F);
    CHECK_EQUAL(velocityOf(test::game.player, {.z = -30.0F}).z, -30.0F); /* falls in */

    constexpr int32_t limp = 4;
    movement.state = limp;
    test::frame();
    CHECK_EQUAL(velocityOf(test::game.player).x, 1.0F);
    movement.state = 0;
    movement.nextState = limp;
    test::frame();
    CHECK_EQUAL(velocityOf(test::game.player).x, 1.0F);
    movement.nextState = 0;
    test::frame();
    CHECK_EQUAL(velocityOf(test::game.player).x, 2.0F);

    Swimming::result = 0;
    test::frame();
    CHECK_EQUAL(velocityOf(test::game.player).x, 1.0F);
}

TEST(swimsFasterWhereTheCodeCannotBeChanged) {
    openSwimming();
    chooseTwice();
    test::frame();
    request().state = CodeHookBox::State::Refused;
    Move::count = 0;
    test::frames(3);
    CHECK_EQUAL(Move::count, 3);
}
