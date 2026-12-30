#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "vehicle/flight_model.hpp"

#include "ol/ol.hpp"

#include <cmath>

using namespace ol;
using namespace flight;

namespace {

/* --- The calculation, with a pretend world that has only gravity and a flat ground ---------------------------- */

constexpr float standing = 0.8F; /* metres, the middle of a car on its wheels */
constexpr Speeds usual = {.takeOff = 25.0F, .top = 55.0F};

Vec3 turned(const Vec3 &direction, const Vec3 &spin, float seconds) {
    const float angle = spin.length() * seconds;
    const Vec3 axis = spin.normalized();
    const Vec3 across = {.x = (axis.y * direction.z) - (axis.z * direction.y),
                         .y = (axis.z * direction.x) - (axis.x * direction.z),
                         .z = (axis.x * direction.y) - (axis.y * direction.x)};
    return ((direction * std::cos(angle)) + (across * std::sin(angle)) +
            (axis * (axis.dot(direction) * (1.0F - std::cos(angle)))))
        .normalized();
}

struct TestAir {
    Flight flight;
    Body body = {.velocity = {}, .attitude = {}, .height = standing};
    float frame = 1.0F / 30.0F;
    bool wasFlown = false; /* in the last frame */

    static TestAir inAir(float speed) {
        TestAir world;
        world.body = {.velocity = {.y = speed}, .attitude = {}, .height = 500.0F};
        return world;
    }

    /* The nose points up by an angle, and it flies there. */
    static TestAir climbing(float speed, float angle) {
        TestAir world = inAir(speed);
        world.body.attitude.forward = {.y = std::cos(angle), .z = std::sin(angle)};
        world.body.velocity = world.body.attitude.forward * speed;
        return world;
    }

    void step(const Controls &controls) {
        Motion motion;
        wasFlown = flight.update(body, controls, usual, frame, motion);
        if (wasFlown) {
            Attitude &attitude = body.attitude;
            Vec3 spin = (attitude.right * motion.spin.pitch) + (attitude.forward * motion.spin.roll);
            spin.z += motion.spin.yaw;
            attitude = {.forward = turned(attitude.forward, spin, frame), .right = turned(attitude.right, spin, frame)};
            body.velocity = motion.velocity;
        }
        body.velocity.z -= gravity * frame;
        body.height += body.velocity.z * frame;
        if (body.height < standing) {
            body.height = standing;
            body.velocity.z = 0.0F;
        }
    }

    void run(float seconds, const Controls &controls) {
        const auto steps = static_cast<int32_t>(std::lround(seconds / frame));
        for (int32_t i = 0; i < steps; i++) {
            step(controls);
        }
    }

    [[nodiscard]] float speed() const { return body.velocity.length(); }
    [[nodiscard]] float bank() const { return -body.attitude.right.z; } /* to the right */
};

constexpr Controls fullThrottle = {.throttle = true};
constexpr Controls pullBack = {.pitch = 1.0F, .throttle = true};

bool isNear(float value, float wanted, float most) {
    return std::fabs(value - wanted) <= most;
}

} // namespace

TEST(flightStartsWhenFastAndPulled) {
    TestAir slow;
    slow.body.velocity = {.y = 20.0F};
    slow.run(1.0F, pullBack);
    CHECK(!slow.wasFlown);
    CHECK_EQUAL(slow.body.height, standing);

    TestAir fast;
    fast.body.velocity = {.y = 30.0F};
    fast.run(5.0F, fullThrottle); /* on the road */
    CHECK(!fast.wasFlown);
    CHECK_EQUAL(fast.body.velocity.y, 30.0F);
    fast.run(5.0F, {.pitch = 1.0F, .roll = 1.0F, .throttle = true}); /* only steers */
    CHECK(!fast.wasFlown);
    fast.run(1.5F, pullBack);
    CHECK(fast.wasFlown);
    CHECK(fast.body.height > 5.0F);
}

TEST(flightDoesNotStartBackwards) {
    TestAir world;
    world.body.velocity = {.y = -30.0F};
    world.run(1.0F, pullBack);
    CHECK(!world.wasFlown);
}

TEST(flightKeepsItsHeightAndReachesTheTopSpeed) {
    TestAir world = TestAir::inAir(30.0F);
    world.run(40.0F, fullThrottle);
    CHECK(isNear(world.speed(), usual.top, 1.5F));
    CHECK(isNear(world.body.velocity.z, 0.0F, 0.5F));
    CHECK(isNear(world.body.height, 500.0F, 15.0F));
}

TEST(flightWithoutThrottleGlidesDown) {
    TestAir world = TestAir::inAir(50.0F);
    world.run(5.0F, {});
    const float after5 = world.speed();
    CHECK(after5 < 50.0F);
    CHECK(after5 > 35.0F);
    world.run(35.0F, {});
    CHECK(world.wasFlown);
    CHECK(world.body.velocity.z < -1.0F);
    CHECK(world.body.velocity.z > -12.0F);
}

TEST(flightStallsAndRecovers) {
    TestAir world = TestAir::climbing(26.0F, 60.0F * 3.14159F / 180.0F);
    world.run(5.0F, {});
    CHECK(world.body.velocity.z < -3.0F);
    CHECK(world.body.attitude.forward.z < 0.0F); /* the nose drops */
    world.run(6.0F, fullThrottle);
    CHECK(world.speed() > usual.takeOff);
    world.run(1.5F, pullBack);
    CHECK(world.body.velocity.z > 0.0F);
}

TEST(flightBrakesInTheAir) {
    TestAir world = TestAir::inAir(50.0F);
    TestAir braking = TestAir::inAir(50.0F);
    world.run(2.0F, {});
    braking.run(2.0F, {.brake = true});
    CHECK(braking.speed() < world.speed() - 10.0F);
    CHECK(braking.speed() > 10.0F);
}

TEST(flightClimbsSlowerAndDivesFaster) {
    constexpr float angle = 0.5F;
    TestAir up = TestAir::climbing(50.0F, angle);
    TestAir down = TestAir::climbing(50.0F, -angle);
    up.run(4.0F, fullThrottle);
    down.run(4.0F, fullThrottle);
    CHECK(up.speed() < 46.0F);
    CHECK(up.body.height > 540.0F);
    CHECK(down.speed() > usual.top + 2.0F);
    CHECK(down.speed() < usual.top * 1.5F);
}

TEST(flightTurnsWhereItBanks) {
    TestAir world = TestAir::inAir(50.0F);
    world.run(0.4F, {.roll = 1.0F, .throttle = true});
    CHECK(world.bank() > 0.4F);
    world.run(2.0F, {.pitch = 0.2F, .throttle = true}); /* any use of the stick keeps the bank */
    CHECK(world.bank() > 0.3F);
    CHECK(world.body.velocity.x > 15.0F); /* to the right */
    world.run(5.0F, fullThrottle);
    CHECK(isNear(world.bank(), 0.0F, 0.05F)); /* the wings level out */
    CHECK(world.body.height > 480.0F);

    TestAir rudder = TestAir::inAir(50.0F);
    rudder.run(2.0F, {.yaw = 1.0F, .throttle = true});
    CHECK(rudder.body.velocity.x < -15.0F);
    CHECK(isNear(rudder.bank(), 0.0F, 0.1F));
}

TEST(flightComesBackFromUpsideDown) {
    TestAir world = TestAir::inAir(50.0F);
    world.body.attitude.right = {.x = -1.0F};
    world.run(6.0F, fullThrottle);
    CHECK(world.body.attitude.up().z > 0.9F);
}

TEST(flightIsTheSameWithMoreFrames) {
    const auto fly = [](float frame) {
        TestAir world = TestAir::inAir(40.0F);
        world.frame = frame;
        world.run(0.5F, {.roll = 1.0F, .throttle = true});
        world.run(2.0F, {.pitch = 0.5F, .throttle = true});
        world.run(3.0F, fullThrottle);
        world.run(2.0F, {.brake = true});
        return world;
    };
    const TestAir slow = fly(1.0F / 30.0F);
    const TestAir fast = fly(1.0F / 60.0F);
    CHECK(isNear(slow.speed(), fast.speed(), 1.0F));
    CHECK(isNear(slow.body.height, fast.body.height, 4.0F));
    CHECK(slow.body.velocity.normalized().dot(fast.body.velocity.normalized()) > 0.99F);
}

TEST(flightLandsAndDrives) {
    TestAir world = TestAir::inAir(28.0F);
    world.body.height = 6.0F;
    const Controls flare = {.pitch = 0.4F, .brake = true};
    world.run(6.0F, flare);
    CHECK(!world.wasFlown);
    CHECK_EQUAL(world.body.height, standing);

    /* The stick is still back, so it stays on the ground until it was let go. */
    world.body.velocity = {.y = 30.0F};
    world.body.attitude = {};
    world.run(1.0F, pullBack);
    CHECK(!world.wasFlown);
    world.run(0.1F, {});
    world.body.velocity = {.y = 30.0F};
    world.run(1.0F, pullBack);
    CHECK(world.wasFlown);
}

TEST(flightLetsACrashHappen) {
    TestAir world = TestAir::inAir(50.0F);
    world.run(1.0F, fullThrottle);
    CHECK(world.wasFlown);
    world.body.velocity = {.y = -5.0F}; /* a wall */
    world.step(fullThrottle);
    CHECK(!world.wasFlown);
    world.body.velocity = {.y = 40.0F};
    world.step(fullThrottle);
    CHECK(!world.wasFlown);
    world.run(1.0F, fullThrottle);
    CHECK(world.wasFlown);
}

TEST(flightTakesOffSoonerWithALowTopSpeed) {
    CHECK_EQUAL(speedsFor(100.0F).takeOff, 18.0F);
    CHECK(speedsFor(14.0F).takeOff < 8.0F);
}

/* --- In the game ---------------------------------------------------------------------------------------------- */

namespace {

using Entities = test::FakeEntities<1>;
using Velocity = test::Recorded<natives::entitySetVelocity>;
using SpinNative = test::Recorded<natives::entitySpin>;
using Health = test::Recorded<natives::entityHealth>;
using Seat = test::Recorded<menu::natives::pedSeat>;

constexpr size_t archetypeField = 0x20;
constexpr size_t rightField = 0x40;
constexpr size_t modelField = 0x60;
constexpr float northwards = 40.0F;

alignas(8) uint8_t archetype[modelField + sizeof(uint64_t)];
bool isInside;
float surface; /* the height of the ground */
Vec3 carVelocity;

template <typename T> void answer(NativeContext *context, const T &value) {
    __builtin_memcpy(context->result, &value, sizeof value);
}

/* High above the ground and fast, in one of these. */
void sitIn(VehicleModel model, const char *settings = "flying_car=1\n") {
    test::start(settings);
    Entities::use(EntityKind::Vehicle);
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, modelField);
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, fake::forwardField);
    Entities::set(0, fake::kindField, EntityKind::Vehicle);
    __builtin_memcpy(archetype + modelField, &model, sizeof model);
    Entities::set(0, archetypeField, static_cast<const uint8_t *>(archetype));
    Entities::set(0, rightField, Vec3{.x = 1.0F});
    Entities::set(0, fake::forwardField, Vec3{.y = 1.0F});
    isInside = true;
    surface = fake::playerPosition.z - 300.0F;
    carVelocity = {.y = northwards};
    test::put(
        natives::pedVehicle,
        +[](NativeContext *context) { answer(context, isInside ? Entities::handle(0) : Handle{}); });
    test::put(natives::entityVelocity, +[](NativeContext *context) { answer(context, carVelocity); });
    test::put(
        natives::entityHeight, +[](NativeContext *context) { answer(context, fake::playerPosition.z - surface); });
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            __builtin_memcpy(context->args[3].p, &surface, sizeof surface);
            answer(context, uint64_t{1});
        });
    Velocity::use();
    SpinNative::use();
    Health::use();
    Health::result = 100;
    Seat::use();
    Seat::result = static_cast<uint64_t>(seats::driver);
}

} // namespace

TEST(flyingCarIsMovedWithItsOwnButtons) {
    sitIn(VehicleModel::Banshee);
    const uint32_t hidden = test::frame(buttons::r2 | buttons::l1);
    CHECK_EQUAL(Velocity::count, 1);
    CHECK_EQUAL(SpinNative::count, 1);
    CHECK(Velocity::argument<Vec3>(2).y > northwards);
    CHECK_EQUAL(test::frame(buttons::r2 | buttons::l1) & (buttons::l1 | buttons::r2), buttons::l1);
    CHECK_EQUAL(hidden & buttons::r2, 0U);
}

TEST(cameraFliesBehindTheCarUntilItIsTurned) {
    static Vec3 look;
    using Camera = test::Recorded<menu::natives::cameraAim>;
    sitIn(VehicleModel::Banshee);
    look = {.x = 1.0F}; /* to the right of the car */
    test::put(addresses::cameraForward, &look);
    Camera::use();
    test::frame(buttons::r2);
    CHECK_EQUAL(Camera::count, 1);
    CHECK(Camera::argument<float>(0) < 0.0F); /* still to the right, but less */
    CHECK(Camera::argument<float>(0) > -1.57F);
    CHECK(Camera::argument<float>(1) < 0.0F);

    test::frame(buttons::r2, {.x = 100, .y = 0});
    test::frame(buttons::r2);
    CHECK_EQUAL(Camera::count, 1);
}

TEST(flyingCarIsLeftAloneWhenItShouldNotFly) {
    sitIn(VehicleModel::Banshee, "flying_car=0\n");
    test::frames(5);
    CHECK_EQUAL(Velocity::count, 0);

    for (const VehicleKind kind : {VehicleKind::Plane, VehicleKind::Helicopter}) {
        sitIn(vehiclesOf(kind)[0].model);
        test::frames(5);
        CHECK_EQUAL(Velocity::count, 0);
        CHECK_EQUAL(SpinNative::count, 0);
    }

    sitIn(VehicleModel::Banshee);
    Seat::result = static_cast<uint64_t>(seats::passenger);
    test::frames(5);
    CHECK_EQUAL(Velocity::count, 0);

    sitIn(VehicleModel::Banshee);
    surface = fake::playerPosition.z - 1.0F; /* on the road */
    test::frames(5);
    CHECK_EQUAL(Velocity::count, 0);
    CHECK_EQUAL(SpinNative::count, 0);
}

TEST(flyingCarIsLetGoWhenThePlayerDies) {
    sitIn(VehicleModel::Banshee);
    test::frame();
    CHECK_EQUAL(Velocity::count, 1);
    Health::result = 0;
    test::frames(5);
    CHECK_EQUAL(Velocity::count, 1);
}

TEST(flyingCarIsLetGoWhenThePlayerJumpsOut) {
    sitIn(VehicleModel::Banshee);
    test::frame();
    CHECK_EQUAL(Velocity::count, 1);
    isInside = false;
    CHECK_EQUAL(test::frame(buttons::l1) & buttons::l1, buttons::l1); /* still hidden, from the frame before */
    test::frame();
    CHECK_EQUAL(test::frame(buttons::l1) & buttons::l1, 0U);
    CHECK_EQUAL(Velocity::count, 1);
}

TEST(flyingCarStopsWithItsSwitch) {
    sitIn(VehicleModel::Banshee);
    test::frame();
    CHECK_EQUAL(Velocity::count, 1);
    test::openMenu();
    CHECK(rows::choose("Flying vehicle"));
    const int32_t before = Velocity::count;
    test::frames(5);
    CHECK_EQUAL(Velocity::count, before);
}

TEST(flyingCarGoesWhereThePlayerLooksInTheOtherStyle) {
    sitIn(VehicleModel::Banshee, "flying_car=1\nflying_style=1\n");
    test::frames(5);
    CHECK_EQUAL(Velocity::count, 0);
    test::frame(buttons::r1);
    CHECK_EQUAL(Velocity::count, 1);
    CHECK_EQUAL(SpinNative::count, 0);
}
