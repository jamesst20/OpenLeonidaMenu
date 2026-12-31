#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_fall.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "self/self.hpp"

#include <cstring>

/* The player comes down on their feet. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<1>;
using CanRagdoll = test::Recorded<menu::natives::pedCanRagdoll>;
using IsDown = test::Recorded<menu::natives::pedIsDown>;
using IsJumping = test::Recorded<menu::natives::pedJumping>;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;

constexpr uint8_t fallDamage = 10;

Vec3 velocity;
float groundBelow; /* metres below the middle of the player */
float fallScale;
float height; /* of the player above the ground */
Handle vehicle;

void start(const char *settings = nullptr) {
    test::start(settings);
    CanRagdoll::use();
    IsDown::use();
    IsJumping::use();
    SetVelocity::use();
    velocity = {.x = 2.0F};
    groundBelow = 1.0F;
    fallScale = 1.0F;
    height = 1.0F;
    vehicle = {};
    test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = height; });
    test::put(
        natives::pedVehicle, +[](NativeContext *context) { std::memcpy(context->result, &vehicle, sizeof vehicle); });
    test::put(
        natives::entityVelocity,
        +[](NativeContext *context) { std::memcpy(context->result, &velocity, sizeof velocity); });
    test::put(
        natives::pedDamageScale, +[](NativeContext *context) {
            if (context->args[2].u == fallDamage) {
                fallScale = context->args[3].f;
            }
        });
    test::put(natives::rayStart, +[](NativeContext *context) { context->result[0].i = 1; });
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            *static_cast<int32_t *>(context->args[1].p) = 1;
            *static_cast<Vec3 *>(context->args[2].p) = fake::playerPosition - Vec3{.z = groundBelow};
            context->result[0].i = 2;
        });
}

bool canFallOver() {
    return CanRagdoll::args[2].u != 0;
}

} // namespace

TEST(slowsAFallDownRightAboveTheGround) {
    start();
    velocity.z = -30.0F;
    groundBelow = 3.0F;
    landOnFeet();
    CHECK_EQUAL(SetVelocity::argument<Vec3>(2).z, -20.0F);
    CHECK_EQUAL(SetVelocity::argument<Vec3>(2).x, 2.0F);
    groundBelow = 1.1F;
    landOnFeet();
    CHECK_EQUAL(SetVelocity::argument<Vec3>(2).z, -6.0F);
    velocity.z = -5.0F;
    landOnFeet();
    CHECK_EQUAL(SetVelocity::count, 2);
}

TEST(aFallHurtsAgainSomeTimeAfterTheLanding) {
    start();
    velocity.z = -5.0F;
    landOnFeet();
    test::frame();
    CHECK(!canFallOver());
    CHECK_EQUAL(fallScale, 0.0F);
    velocity.z = 0.0F;
    landOnFeet();
    test::frames(10);
    CHECK(!canFallOver());
    test::frames(20);
    CHECK(canFallOver());
    CHECK_EQUAL(fallScale, 1.0F);
}

TEST(theGameOnlySeesASmallFall) {
    start();
    const float place = fake::playerPosition.z;
    FakeFall::from(place + 160.0F);
    test::frames(3);
    CHECK_EQUAL(FakeFall::start(), place + 160.0F);

    velocity.z = -5.0F;
    landOnFeet();
    test::frame();
    CHECK_EQUAL(FakeFall::start(), place + 2.5F);
    CHECK_EQUAL(FakeFall::distance(), 2.5F);
    CHECK_EQUAL(FakeFall::landingStart(), place + 2.5F);
    CHECK_EQUAL(FakeFall::shownStart(), place + 2.5F);
}

/* Such as in a leap, in which the menu moves them. */
TEST(aFallWithoutSpeedEndsOnTheFeetToo) {
    constexpr int32_t longFall = 90; /* frames */
    start();
    const float place = fake::playerPosition.z;
    height = 10.0F;
    for (int32_t i = 0; i < longFall; i++) {
        FakeFall::from(place + 10.0F);
        landOnFeet();
        test::frame();
        CHECK(!canFallOver());
        CHECK_EQUAL(FakeFall::start(), place + 2.5F);
        CHECK_EQUAL(FakeFall::landingStart(), place + 2.5F);
    }
    CHECK_EQUAL(SetVelocity::count, 0);
    height = 1.0F;
    landOnFeet();
    test::frames(10);
    CHECK(!canFallOver());
    test::frames(20);
    CHECK(canFallOver());
}

TEST(aFlightInAVehicleIsNoFall) {
    start();
    Cars::use(EntityKind::Vehicle);
    vehicle = Cars::handle(0);
    height = 50.0F;
    velocity.z = -30.0F;
    landOnFeet();
    test::frame();
    CHECK_EQUAL(CanRagdoll::count, 0);
    CHECK_EQUAL(SetVelocity::count, 0);
}

TEST(aSmallFallStaysAsItIs) {
    start();
    const float place = fake::playerPosition.z;
    FakeFall::from(place + 1.0F);
    velocity.z = -5.0F;
    landOnFeet();
    test::frame();
    CHECK_EQUAL(FakeFall::start(), place + 1.0F);
    CHECK_EQUAL(FakeFall::landingStart(), place + 1.0F);
}

TEST(aFallStaysHarmlessWithInfiniteHealth) {
    start("infinite_health=1\n");
    velocity.z = -5.0F;
    landOnFeet();
    test::frames(40);
    CHECK_EQUAL(fallScale, 0.0F);
}

TEST(someoneWhoWasKnockedOverIsLeftAlone) {
    start();
    IsDown::result = 1;
    velocity.z = -30.0F;
    landOnFeet();
    test::frame();
    CHECK_EQUAL(CanRagdoll::count, 0);
    CHECK_EQUAL(SetVelocity::count, 0);
}
