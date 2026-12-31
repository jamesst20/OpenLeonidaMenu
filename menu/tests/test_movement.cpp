#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "self/self.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

using Freeze = test::Recorded<natives::entityFreeze>;
using Move = test::Recorded<natives::entityMove>;
using RayStart = test::Recorded<natives::rayStart>;
using Velocity = test::Recorded<natives::entityVelocity>;

constexpr const char *noClip = "No clip";
constexpr Vec3 cameraForward = {.y = 1.0F};

bool isJumping;
bool isBlocked;
float fallSpeed;

Vec3 movedTo() {
    return Move::argument<Vec3>(2);
}

void openMovement() {
    test::start();
    Freeze::use();
    Move::use();
    RayStart::use();
    Velocity::use();
    test::put(menu::natives::pedJumping, +[](NativeContext *context) { context->result[0].u = isJumping ? 1 : 0; });
    test::put(natives::frameTime, +[](NativeContext *context) { context->result[0].f = 0.05F; });
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            const int32_t hit = isBlocked ? 1 : 0;
            std::memcpy(context->args[1].p, &hit, sizeof hit);
            context->result[0].u = 2;
        });
    test::put(addresses::cameraForward, &cameraForward);
    test::putRest(needs<landNeeds>);
    isJumping = false;
    isBlocked = false;
    test::openMenu();
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Run & jump"));
}

} // namespace

TEST(superJumpCarriesThePlayerUp) {
    openMovement();
    CHECK(rows::choose("Super jump"));
    test::frame();
    CHECK_EQUAL(Move::count, 0);

    isJumping = true;
    test::frame();
    CHECK_EQUAL(Move::count, 1);
    CHECK(movedTo().z > fake::playerPosition.z + 0.3F);
    isJumping = false;
    test::frames(60);
    /* 3 m at 7.7 m/s take 0.78 s, which is 16 frames. */
    CHECK_EQUAL(Move::count, 16);
    CHECK(rows::choose("Super jump"));
}

TEST(superJumpLandsOnTheFeet) {
    using CanRagdoll = test::Recorded<menu::natives::pedCanRagdoll>;
    using SetVelocity = test::Recorded<natives::entitySetVelocity>;
    openMovement();
    CanRagdoll::use();
    SetVelocity::use();
    test::put(
        natives::entityVelocity, +[](NativeContext *context) {
            const Vec3 velocity = {.z = -fallSpeed};
            std::memcpy(context->result, &velocity, sizeof velocity);
        });
    fallSpeed = 20.0F;
    test::frames(5);
    CHECK_EQUAL(CanRagdoll::count, 0);

    CHECK(rows::choose("Super jump"));
    test::frames(5);
    CHECK(CanRagdoll::count > 0);
    CHECK_EQUAL(CanRagdoll::args[2].u, 0U);
    CHECK_EQUAL(SetVelocity::count, 0); /* still high up */
    isBlocked = true;
    test::frame();
    CHECK(SetVelocity::argument<Vec3>(2).z > -20.0F);

    fallSpeed = 0.0F;
    CHECK(rows::choose("Super jump"));
    test::frames(30);
    CHECK_EQUAL(CanRagdoll::args[2].u, 1U);
}

/* The menu carries them forward, so their speed does not show the fall. */
TEST(aLeapOfHulkEndsOnTheFeet) {
    using CanRagdoll = test::Recorded<menu::natives::pedCanRagdoll>;
    static float height;
    openMovement();
    CanRagdoll::use();
    test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = height; });
    test::putRest(needs<Entity::invincibleNeeds, menu::natives::pedMeleeTarget>);
    fallSpeed = 0.0F;
    test::press(buttons::circle);
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Hulk"));
    height = 1.0F;
    test::frames(30);
    CHECK_EQUAL(CanRagdoll::count, 0);

    isJumping = true;
    test::frames(2);
    isJumping = false;
    height = 10.0F;
    for (int32_t i = 0; i < 60; i++) {
        test::frame();
        CHECK_EQUAL(CanRagdoll::args[2].u, 0U);
    }
    height = 1.0F;
    test::frames(30);
    CHECK_EQUAL(CanRagdoll::args[2].u, 1U);
    CHECK(rows::choose("Hulk"));
}

TEST(superJumpStopsAtACeiling) {
    openMovement();
    CHECK(rows::choose("Super jump"));
    isBlocked = true;
    isJumping = true;
    test::frame();
    isBlocked = false;
    test::frame();
    CHECK_EQUAL(Move::count, 0);
    CHECK(rows::choose("Super jump"));
}

TEST(noClipHoldsAndLetsGo) {
    openMovement();
    CHECK(rows::choose(noClip));
    CHECK_EQUAL(Freeze::args[2].u, 1);
    const float height = movedTo().z;
    test::frame(buttons::r1);
    CHECK_EQUAL(movedTo().z, height + 0.4F);
    test::frame(buttons::r1 | buttons::l3);
    CHECK_EQUAL(movedTo().z, height + 1.6F);

    CHECK(rows::choose(noClip));
    CHECK_EQUAL(Freeze::args[2].u, 0);
    const int32_t count = Move::count;
    test::frame(buttons::r1);
    CHECK_EQUAL(Move::count, count);
}

TEST(theGameDoesNotSeeTheFlyingButtons) {
    constexpr uint32_t flying = buttons::l1 | buttons::r1 | buttons::l3;
    openMovement();
    CHECK(rows::choose(noClip));
    test::press(test::openCombo);
    test::frames(2);
    const float height = movedTo().z;
    CHECK_EQUAL(test::frame(buttons::l1), flying);
    test::frame(buttons::l1);
    CHECK(movedTo().z < height);
    CHECK_EQUAL(test::frame(flying | buttons::r2), flying);

    test::openMenu();
    CHECK(rows::choose(noClip));
    test::press(test::openCombo);
    test::frames(2);
    CHECK_EQUAL(test::frame(buttons::l1), 0);
}

TEST(jumpsInTheAirWithTheButtonOfTheControlScheme) {
    openMovement();
    test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = isJumping ? 5.0F : 1.0F; });
    CHECK(rows::select("Multi jump"));
    test::press(buttons::padRight);
    test::press(test::openCombo);
    test::frames(30);
    const auto jumpWith = [](uint32_t button) {
        test::press(button);
        isJumping = true;
        test::frames(2);
        Move::count = 0;
        test::press(button);
        const bool jumpedAgain = Move::count > 0;
        isJumping = false;
        test::frames(60);
        return jumpedAgain;
    };
    CHECK(jumpWith(buttons::cross));
    CHECK(jumpWith(buttons::square));
    CHECK(jumpWith(buttons::cross));

    test::openMenu();
    CHECK(rows::select("Multi jump"));
    test::press(buttons::padLeft);
}

TEST(noClipGoesAlongWithATeleport) {
    static Vec3 place;
    openMovement();
    place = fake::playerPosition;
    test::put(
        natives::entityPosition, +[](NativeContext *context) { std::memcpy(context->result, &place, sizeof place); });
    CHECK(rows::choose(noClip));
    place.x += 500.0F;
    test::frame();
    CHECK_EQUAL(movedTo().x, place.x);
    CHECK(rows::choose(noClip));
}

TEST(theJetpackFliesFromR1UntilTheGround) {
    static float height;
    openMovement();
    test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = height; });
    test::putRest(needs<particleNeeds>);
    test::press(buttons::circle);
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Jetpack"));
    height = 1.0F;
    test::frames(5);
    CHECK_EQUAL(Move::count, 0);
    test::frame(buttons::r1);
    CHECK_EQUAL(Freeze::args[2].u, 1);
    CHECK(movedTo().z > fake::playerPosition.z);
    height = 20.0F;
    const int32_t moves = Move::count;
    test::frames(5);
    CHECK_EQUAL(Move::count, moves + 5);
    height = 1.0F;
    test::frame();
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK_EQUAL(Move::count, moves + 5);
    CHECK(rows::choose("Jetpack"));
}

TEST(goesThroughAWallAndIsSolidAgainBehindIt) {
    using Collision = test::Recorded<menu::natives::entityCollision>;
    static float ground;
    static bool isGroundThere;
    openMovement();
    Collision::use();
    ground = fake::playerPosition.z - 1.0F;
    isGroundThere = true;
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            std::memcpy(context->args[3].p, &ground, sizeof ground);
            context->result[0].u = isGroundThere ? 1 : 0;
        });
    const auto pushStick = [](int8_t way = -128) {
        ol_core_pad(0, 0, way, 0, 0, 0);
        test::game.frameIndex++;
        ol_core_tick();
    };
    CHECK(rows::choose("Walk through walls"));
    pushStick();
    CHECK_EQUAL(Move::count, 0);

    isBlocked = true;
    pushStick();
    CHECK_EQUAL(Collision::args[2].u, 0);
    CHECK_EQUAL(Move::count, 1);
    CHECK(movedTo().y > fake::playerPosition.y);
    CHECK_EQUAL(movedTo().z, fake::playerPosition.z);

    /* In an empty building. */
    isBlocked = false;
    isGroundThere = false;
    for (int32_t i = 0; i < 20; i++) {
        pushStick(0);
    }
    CHECK_EQUAL(Collision::args[2].u, 0);
    CHECK_EQUAL(movedTo().z, fake::playerPosition.z);

    isGroundThere = true;
    pushStick();
    CHECK_EQUAL(Collision::args[2].u, 1);

    /* Without a wall in the way. */
    isGroundThere = false;
    pushStick();
    CHECK_EQUAL(Collision::args[2].u, 0);
    isGroundThere = true;
    pushStick(0);
    CHECK_EQUAL(Collision::count, 4);
    CHECK_EQUAL(Collision::args[2].u, 1);
    CHECK(rows::choose("Walk through walls"));
}
