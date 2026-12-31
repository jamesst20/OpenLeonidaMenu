#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/topple.hpp"
#include "weapon/aim_targets.hpp"
#include "weapon/no_limits.hpp"
#include "weapon/weapon.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace ol;

namespace {

using Bullet = test::Recorded<menu::natives::bullet>;
using RayStart = test::Recorded<natives::rayStart>;
using Health = test::Recorded<natives::entityHealth>;
using Push = test::Recorded<natives::explosion>;
using Shooting = test::Recorded<menu::natives::pedShooting>;
using IsDown = test::Recorded<menu::natives::pedIsDown>;
using People = test::FakeEntities<4>;

Vec3 cameraForward;
constexpr Vec3 ahead = fake::playerPosition + Vec3{.y = 20.0F};
constexpr size_t placeField = 0x70;
constexpr size_t originField = 0xe8;
constexpr uint32_t outInWorld = 4;

bool isHidden;     /* a wall is in the way */
bool isGunBlocked; /* something is in the way of the gun, but not of the camera */
bool isDead[4];

void rayResult(NativeContext *context) {
    const bool isFromGun = RayStart::argument<Vec3>(0).distance(fake::playerPosition) > 0.1F; /* not the camera */
    const int32_t hit = isHidden || (isGunBlocked && isFromGun) ? 1 : 0;
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[2].p, &fake::playerPosition, sizeof(Vec3));
    context->result[0].u = 2;
}

/* Everybody but the player stands ahead of them. */
void position(NativeContext *context) {
    const bool isPlayer = std::memcmp(context->args, &fake::player, sizeof fake::player) == 0;
    std::memcpy(context->result, isPlayer ? &fake::playerPosition : &ahead, sizeof ahead);
}

void addPerson(int32_t slot, const Vec3 &place) {
    People::set(slot, fake::kindField, EntityKind::Person);
    People::set(slot, placeField, place);
    People::set(slot, originField, outInWorld);
}

void openAimbot() {
    cameraForward = {.y = 1.0F};
    test::start();
    Bullet::use();
    RayStart::use();
    Health::use();
    Shooting::use();
    Push::use();
    IsDown::use();
    Health::result = 200;
    isHidden = false;
    isGunBlocked = false;
    People::use(EntityKind::Person);
    test::put(values::entityOrigin, originField);
    addPerson(0, ahead);
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityPlace, placeField);
    test::put(natives::entityPosition, position);
    test::put(natives::rayResult, rayResult);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(addresses::cameraForward, &cameraForward);
    test::put(
        natives::pedCurrentWeapon, +[](NativeContext *context) {
            constexpr Weapon held = Weapon::Duke556;
            std::memcpy(context->args[2].p, &held, sizeof held);
        });
    test::putRest(needs<targetNeeds, Topple::needs>);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Aimbot"));
}

void openSilentAim() {
    openAimbot();
    CHECK(rows::choose("Silent aim"));
}

/*
 * The camera of the game: it goes where the menu asks for, and only turns with the stick in frames without that.
 * Angles are in degrees, to the right and up. The player looks north.
 */
class Camera {
  public:
    static constexpr float stickSpeed = 120.0F; /* for each second */

    static void use(int32_t framesPerSecond) {
        right = 0.0F;
        up = 0.0F;
        requests = 0;
        fastest = 0.0F;
        upBefore = 0.0F;
        frameLength = 1.0F / static_cast<float>(framesPerSecond);
        look();
        test::put(natives::frameTime, +[](NativeContext *context) { context->result[0].f = frameLength; });
        test::put(menu::natives::cameraAim, request);
    }

    static void frame(uint32_t held = buttons::l2) {
        isAsked = false;
        test::frame(held);
        const float before = right;
        if (isAsked) {
            right = askedRight;
            up = askedUp;
            requests++;
            fastest = std::max(fastest, std::hypot(right - before, up - upBefore) / frameLength);
        } else {
            right += static_cast<float>(test::game.seenStick.x) / 128.0F * stickSpeed * frameLength;
            up -= static_cast<float>(test::game.seenStick.y) / 128.0F * stickSpeed * frameLength;
        }
        upBefore = up;
        look();
    }

    static void run(float seconds) {
        const auto frames = static_cast<int32_t>(std::lround(seconds / frameLength));
        for (int32_t i = 0; i < frames; i++) {
            frame();
        }
    }

    static inline float right;
    static inline float up;
    static inline int32_t requests; /* frames in which the menu turned it */
    static inline float fastest;    /* that the menu turned it */

  private:
    static void request(NativeContext *context) {
        isAsked = true;
        askedRight = -context->args[0].f / degree;
        askedUp = context->args[1].f / degree;
    }

    static void look() {
        const float flat = std::cos(up * degree);
        cameraForward = {
            .x = std::sin(right * degree) * flat,
            .y = std::cos(right * degree) * flat,
            .z = std::sin(up * degree),
        };
    }

    static inline bool isAsked;
    static inline float askedRight;
    static inline float askedUp;
    static inline float upBefore;
    static inline float frameLength;
};

/* 20 metres away, with the head this many degrees from the start of the camera. */
void addPersonAt(int32_t slot, float right, float up = 0.0F) {
    constexpr float distance = 20.0F;
    constexpr float toHead = 0.62F;
    addPerson(slot, fake::playerPosition + Vec3{
                                               .x = std::sin(right * degree) * distance,
                                               .y = std::cos(right * degree) * distance,
                                               .z = (std::tan(up * degree) * distance) - toHead,
                                           });
}

void startAiming(const char *help, int32_t framesPerSecond = 60) {
    openAimbot();
    People::use(EntityKind::Person);
    test::put(
        natives::entityHealth, +[](NativeContext *context) {
            const uint64_t slot = context->args[0].u - People::firstHandle;
            context->result[0].u = slot < 4 && isDead[slot] ? 0 : 200;
        });
    std::memset(isDead, 0, sizeof isDead);
    test::putRest(needs<aimbotNeeds>);
    CHECK(rows::choose("Aimbot"));
    if (std::strcmp(help, "Lock on") == 0) {
        CHECK(rows::select("Aim help"));
        test::press(buttons::padRight);
    }
    CHECK(test::shows(help));
    test::press(test::openCombo);
    Camera::use(framesPerSecond);
}

void push(int32_t x, int32_t y) {
    test::game.rightStick = {.x = static_cast<int8_t>(x), .y = static_cast<int8_t>(y)};
}

void flick(int32_t x, int32_t y) {
    push(x, y);
    Camera::run(0.1F);
    push(0, 0);
    Camera::run(0.7F);
}

bool isNear(float value, float wanted, float most = 0.3F) {
    return std::abs(value - wanted) < most;
}

} // namespace

TEST(assistPullsGentlyAndEndsAtTheSamePlace) {
    for (const int32_t framesPerSecond : {30, 60}) {
        startAiming("Assist", framesPerSecond);
        addPersonAt(0, 4.0F, 1.0F);
        Camera::run(0.1F);
        CHECK(Camera::right > 0.2F);
        CHECK(Camera::right < 2.0F);
        Camera::run(1.5F);
        CHECK(isNear(Camera::right, 4.0F));
        CHECK(isNear(Camera::up, 1.0F));
        CHECK(Camera::fastest < 30.5F); /* half of the full strength */
    }
}

TEST(assistTakesAsLongAtAnyFrameRate) {
    float after[2] = {};
    for (int32_t i = 0; i < 2; i++) {
        startAiming("Assist", 30 * (i + 1));
        addPersonAt(0, 5.0F);
        Camera::run(0.2F);
        after[i] = Camera::right;
    }
    CHECK(isNear(after[0], after[1], 0.4F));
}

TEST(assistNeverPullsAcrossTheScreen) {
    startAiming("Assist");
    addPersonAt(0, 9.0F);
    Camera::run(1.0F);
    CHECK_EQUAL(Camera::requests, 0);
}

TEST(theStickAlwaysWinsInAssist) {
    startAiming("Assist");
    addPersonAt(0, 2.0F);
    Camera::run(1.0F);
    CHECK(isNear(Camera::right, 2.0F));

    push(-60, 0);
    Camera::requests = 0;
    Camera::run(0.2F);
    CHECK_EQUAL(Camera::requests, 0);
    CHECK(Camera::right < -3.0F); /* a little slower than without anybody there */
    CHECK(Camera::right > 2.0F - (0.2F * Camera::stickSpeed * 60.0F / 128.0F));

    /* The pull comes back softly. */
    push(0, 0);
    Camera::fastest = 0.0F;
    Camera::run(0.05F);
    CHECK(Camera::fastest < 5.0F);
}

TEST(theStickIsOnlySlowerNearATarget) {
    startAiming("Assist");
    addPersonAt(0, 0.0F);
    Camera::run(0.2F);
    push(127, 0);
    Camera::frame();
    Camera::frame();
    CHECK(test::game.seenStick.x < 115);
    CHECK(test::game.seenStick.x > 80);
    Camera::run(0.5F);
    CHECK_EQUAL(test::game.seenStick.x, 127);
    push(0, 0);
}

TEST(assistFollowsWhoWalks) {
    startAiming("Assist");
    float place = 0.0F;
    for (int32_t i = 0; i < 120; i++) {
        addPersonAt(0, place);
        Camera::frame();
        place += 4.0F / 60.0F; /* degrees */
    }
    CHECK(isNear(Camera::right, place, 1.0F));
}

TEST(lockOnTurnsToTheTargetAndStays) {
    for (const int32_t framesPerSecond : {30, 60}) {
        startAiming("Lock on", framesPerSecond);
        addPersonAt(0, 12.0F, -3.0F);
        Camera::frame();
        CHECK(Camera::right > 0.0F);
        CHECK(Camera::right < 7.0F);
        Camera::run(0.8F);
        CHECK(isNear(Camera::right, 12.0F));
        CHECK(isNear(Camera::up, -3.0F));

        /* Nobody is on that side, so it stays. */
        flick(120, 0);
        CHECK(isNear(Camera::right, 12.0F));
    }
}

TEST(aFlickGoesToTheNextOnThatSide) {
    startAiming("Lock on");
    addPersonAt(0, 0.0F);
    addPersonAt(1, 8.0F);
    addPersonAt(2, 16.0F);
    addPersonAt(3, -8.0F, 6.0F);
    Camera::run(0.5F);
    CHECK(isNear(Camera::right, 0.0F));
    flick(120, 0);
    CHECK(isNear(Camera::right, 8.0F));
    flick(127, 20);
    CHECK(isNear(Camera::right, 16.0F));
    flick(-120, 0);
    CHECK(isNear(Camera::right, 8.0F));
    flick(-120, 0);
    CHECK(isNear(Camera::right, 0.0F));
    flick(0, -120); /* up */
    CHECK(isNear(Camera::right, -8.0F));
    CHECK(isNear(Camera::up, 6.0F));
    flick(0, 120);
    CHECK(isNear(Camera::right, 0.0F));
}

TEST(aHeldStickGoesOnAfterAPause) {
    startAiming("Lock on");
    addPersonAt(0, 0.0F);
    addPersonAt(1, 8.0F);
    addPersonAt(2, 16.0F);
    Camera::run(0.5F);
    push(120, 0);
    Camera::run(0.38F);
    CHECK(Camera::right < 8.5F);
    Camera::run(0.35F);
    CHECK(Camera::right > 12.0F);
    push(0, 0);
}

TEST(aStickThatWasPushedBeforeIsNoFlick) {
    startAiming("Lock on");
    addPersonAt(0, 0.0F);
    addPersonAt(1, 8.0F);
    push(120, 0);
    Camera::run(1.0F);
    CHECK(isNear(Camera::right, 0.0F));
    push(0, 0);
}

TEST(lockOnGoesToTheNextAfterADeath) {
    startAiming("Lock on");
    addPersonAt(0, 0.0F);
    addPersonAt(1, 8.0F);
    Camera::run(0.5F);
    isDead[0] = true;
    Camera::requests = 0;
    Camera::run(0.2F);
    CHECK_EQUAL(Camera::requests, 0);
    Camera::run(0.8F);
    CHECK(isNear(Camera::right, 8.0F));
}

TEST(lockOnCanWaitForTheStickAfterADeath) {
    startAiming("Lock on");
    test::openMenu();
    CHECK(rows::choose("Lock on to the next after a kill"));
    test::press(test::openCombo);
    addPersonAt(0, 0.0F);
    addPersonAt(1, 8.0F);
    Camera::run(0.5F);
    isDead[0] = true;
    Camera::run(1.0F);
    CHECK(isNear(Camera::right, 0.0F));
    flick(120, 0);
    CHECK(isNear(Camera::right, 8.0F, 0.5F));
}

TEST(wallsAndDistanceLetGo) {
    for (const char *help : {"Assist", "Lock on"}) {
        startAiming(help);
        addPersonAt(0, 3.0F);
        Camera::run(1.0F);
        CHECK(isNear(Camera::right, 3.0F));

        isHidden = true;
        Camera::run(0.3F); /* only for a moment */
        addPersonAt(0, 2.0F);
        Camera::run(0.05F);
        CHECK(Camera::right < 2.99F);
        Camera::run(0.3F);
        Camera::requests = 0;
        Camera::run(0.5F);
        CHECK_EQUAL(Camera::requests, 0);

        isHidden = false;
        addPersonAt(0, 3.0F);
        Camera::run(1.0F);
        CHECK(isNear(Camera::right, 3.0F));
        addPerson(0, fake::playerPosition + Vec3{.y = 90.0F});
        Camera::run(0.2F);
        Camera::requests = 0;
        Camera::run(0.5F);
        CHECK_EQUAL(Camera::requests, 0);
    }
}

TEST(leavesThoseAloneWhomTheGunCannotHit) {
    for (const char *help : {"Assist", "Lock on"}) {
        startAiming(help);
        isGunBlocked = true;
        addPersonAt(0, 3.0F);
        Camera::run(0.5F);
        CHECK_EQUAL(Camera::requests, 0);
        isGunBlocked = false;
        Camera::run(1.0F);
        CHECK(isNear(Camera::right, 3.0F));
    }
}

TEST(nothingTurnsTheCameraWithoutL2) {
    startAiming("Lock on");
    addPersonAt(0, 3.0F);
    Camera::run(0.5F);
    Camera::requests = 0;
    push(100, 0);
    Camera::frame(0);
    Camera::frame(0);
    CHECK_EQUAL(Camera::requests, 0);
    CHECK_EQUAL(test::game.seenStick.x, 100);
    push(0, 0);
}

TEST(whoShootsAtThePlayerComesFirst) {
    startAiming("Lock on");
    addPersonAt(0, 4.0F);
    addPersonAt(1, -5.0F);
    test::put(
        menu::natives::pedGroup, +[](NativeContext *context) {
            constexpr uint64_t hatesPlayer = 0x4bad542c;
            context->result[0].u = context->args[0].u == People::firstHandle + 1 ? hatesPlayer : 0;
        });
    Camera::run(1.0F);
    CHECK(isNear(Camera::right, -5.0F));
}

TEST(shotsFindTheTarget) {
    openSilentAim();
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);

    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 1);
    CHECK_EQUAL(Bullet::args[6].u, static_cast<uint64_t>(Weapon::Duke556));
    CHECK(Bullet::argument<Vec3>(0).y < ahead.y);
    CHECK(Bullet::argument<Vec3>(2).y > ahead.y);
}

TEST(enemiesAreAlsoThoseWhoFightForTheirOwnReasons) {
    static bool isFighting;
    isFighting = false;
    openSilentAim();
    test::put(menu::natives::pedInCombat, +[](NativeContext *context) { context->result[0].u = isFighting ? 1 : 0; });
    targetRules.enemiesOnly = true;
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);
    isFighting = true;
    test::frame();
    CHECK_EQUAL(Bullet::count, 1);
    targetRules.enemiesOnly = false;
}

TEST(silentShotsHurtProtectedPeople) {
    using Vulnerable = test::Recorded<menu::natives::entitySetVulnerable>;
    openSilentAim();
    Vulnerable::use();
    test::putRest(needs<hurtProtectedNeeds>);
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Vulnerable::count, 0);
    hurtProtected = true;
    test::frame();
    CHECK_EQUAL(Vulnerable::count, 1);
    CHECK_EQUAL(Bullet::count, 2);
    hurtProtected = false;
}

TEST(silentShotsCanOnlyKnockDown) {
    openSilentAim();
    CHECK(rows::select("Silent shots"));
    test::press(buttons::padRight);
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);
    CHECK_EQUAL(Push::count, 1);
    CHECK(Push::argument<Vec3>(0).y < ahead.y);
    Shooting::result = 0;
    test::frames(12);
    CHECK_EQUAL(Push::count, 2); /* they still stand */
    IsDown::result = 1;
    test::frames(30);
    CHECK_EQUAL(Push::count, 2);
    test::press(buttons::padLeft);
}

TEST(shotsFindWhomTheGunCannotHit) {
    openSilentAim();
    isGunBlocked = true;
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 1);
}

TEST(shotsDoNotFindWhoIsBehindAWall) {
    openSilentAim();
    isHidden = true;
    Shooting::result = 1;
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);
}

TEST(helpsPassengersButNotDrivers) {
    using PedVehicle = test::Recorded<natives::pedVehicle>;
    using Seat = test::Recorded<menu::natives::pedSeat>;
    constexpr float slope = 10.0F * degree;
    constexpr int32_t vehicle = 3;
    startAiming("Lock on");
    PedVehicle::use();
    Seat::use();
    PedVehicle::result = People::firstHandle + vehicle;
    People::set(vehicle, fake::forwardField, Vec3{.y = std::cos(slope), .z = std::sin(slope)});
    People::set(vehicle, fake::kindField, EntityKind::Vehicle);
    addPersonAt(0, 0.0F);
    Seat::result = static_cast<uint64_t>(seats::driver);
    Camera::run(0.2F);
    CHECK_EQUAL(Camera::requests, 0);

    /* The game adds the slope that the vehicle stands on. */
    Seat::result = seats::passenger;
    Camera::frame();
    CHECK_EQUAL(Camera::requests, 1);
    CHECK(isNear(Camera::up, -10.0F));
}

TEST(aimSnapTurnsAtOnceAndThenLetsGo) {
    startAiming("Lock on");
    test::openMenu();
    CHECK(rows::choose("Aimbot")); /* off */
    test::press(test::openCombo);
    addPersonAt(0, 12.0F);
    aimSnap = true;
    Camera::run(0.5F);
    CHECK(isNear(Camera::right, 12.0F));
    CHECK(Camera::requests <= 6);
    aimSnap = false;
}
