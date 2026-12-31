#include "check.hpp"
#include "fake_moves.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "weapon/weapon.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <map>

/* Punches that throw what they hit. */

using namespace ol;

namespace {

using State = FakeMoves::State;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;

constexpr Vec3 car = {.x = 1.0F, .y = 2.2F, .z = 0.7F}; /* from the middle to the sides */
constexpr Vec3 bus = {.x = 1.3F, .y = 6.0F, .z = 1.6F};
constexpr Vec3 bike = {.x = 0.4F, .y = 1.1F, .z = 0.5F};

constexpr uint32_t rightHand = textKeyOf("SKEL_R_Hand");
constexpr uint32_t leftHand = textKeyOf("SKEL_L_Hand");
constexpr uint32_t rightFoot = textKeyOf("SKEL_R_Foot");

constexpr float hit = 0.4F; /* the phase in which a blow starts to hit */

/* The player among vehicles, with Super punch on and a blow to give. */
struct Yard {
    static inline Weapon held;
    static inline std::map<uint32_t, Vec3> bones; /* from the middle of the player, along their axes */

    explicit Yard(const Vec3 &size) {
        constexpr size_t boundsField = 0x30; /* of a model */
        constexpr uint32_t playerId = 99;
        test::start();
        FakeStreet::use();
        FakeMoves::use();
        SetVelocity::use();
        constexpr Vec3 east = {.x = 1.0F};
        std::memcpy(fake::playerObject + 0x9c, &playerId, sizeof playerId);
        std::memcpy(fake::playerObject + 0x40, &east, sizeof east);
        std::memcpy(fake::playerObject + 0x70, &fake::playerPosition, 3 * sizeof(float)); /* the cell comes next */
        const Vec3 corners[] = {size * -1.0F, size};
        std::memcpy(FakeStreet::archetypeOfNew() + boundsField, corners, sizeof corners);
        held = Weapon::None;
        bones = {{leftHand, {.y = 0.3F, .z = 0.4F}}, {rightHand, {.y = 0.7F, .z = 0.4F}}, {rightFoot, {.z = -0.9F}}};
        test::put(
            natives::pedCurrentWeapon,
            +[](NativeContext *context) { std::memcpy(context->args[2].p, &held, sizeof held); });
        test::put(
            natives::entityBone, +[](NativeContext *context) {
                const auto name = static_cast<uint32_t>(context->args[2].u);
                context->result[0].i = bones.contains(name) ? static_cast<int32_t>(name >> 1U) : -1;
            });
        test::put(
            menu::natives::entityBonePosition, +[](NativeContext *context) {
                for (const auto &[name, place] : bones) {
                    if (static_cast<int32_t>(name >> 1U) == context->args[2].i) {
                        std::memcpy(context->result, &place, sizeof place);
                    }
                }
            });
        superPunch = true;
    }

    ~Yard() {
        FakeMoves::rest(Player::current());
        test::frames(30); /* until the flight is over */
        superPunch = false;
        explosivePunch = false;
    }

    Yard(const Yard &) = delete;
    Yard &operator=(const Yard &) = delete;

    /* The way is from the player, who looks along y, to the middle of the vehicle. */
    static Vehicle park(const Vec3 &way) { return FakeStreet::addCar(fake::playerPosition + way); }

    /* A whole blow. Returns whether it threw the vehicle. */
    static bool throws(const Vehicle &vehicle, State &blow) {
        SetVelocity::use();
        FakeMoves::start(Player::current(), blow);
        FakeMoves::frames(40);
        FakeMoves::rest(Player::current());
        return SetVelocity::count > 0 && SetVelocity::argument<Handle>(0) == vehicle.handle();
    }
};

} // namespace

TEST(aPunchThrowsAVehicleAtTheMomentOfTheImpact) {
    const Yard yard(car);
    Yard::park({.y = car.y + 0.6F});
    State blow(FakeMoves::punch, hit);
    FakeMoves::start(Player::current(), blow);
    const auto frameLength = frameSeconds() / FakeMoves::clipSeconds;
    while (blow.phase + frameLength < hit) {
        FakeMoves::frames(1);
        CHECK_EQUAL(SetVelocity::count, 0);
    }
    FakeMoves::frames(1);
    CHECK(SetVelocity::count > 0);
    const auto velocity = SetVelocity::argument<Vec3>(2);
    CHECK(velocity.length() > 20.0F);
    CHECK(velocity.dot(Player::current().forward()) > 20.0F);
}

TEST(noButtonThrowsAnythingByItself) {
    const Yard yard(car);
    Yard::park({.y = car.y + 0.6F});
    for (const uint32_t button : {buttons::square, buttons::circle, buttons::r2}) {
        test::press(button);
        test::frames(5);
    }
    CHECK_EQUAL(SetVelocity::count, 0);
}

TEST(aPunchReachesAllOfABus) {
    const Yard yard(bus);
    State blow(FakeMoves::punch, hit);
    CHECK(Yard::throws(Yard::park({.y = bus.y + 0.6F}), blow));
    FakeStreet::place(0, fake::playerPosition + Vec3{.y = 100.0F});
    test::frames(30);
    for (const float along : {0.0F, bus.y - 0.2F, 0.2F - bus.y}) {
        const int32_t slot = FakeStreet::next;
        const Vehicle across = Yard::park({.x = along, .y = bus.x + 0.6F});
        FakeStreet::Entities::set(slot, 0x40, Vec3{.y = -1.0F});
        FakeStreet::Entities::set(slot, 0x50, Vec3{.x = 1.0F});
        blow.phase = 0.0F;
        CHECK(Yard::throws(across, blow));
        FakeStreet::place(slot, fake::playerPosition + Vec3{.y = 100.0F});
        test::frames(30);
    }
}

TEST(aKickThrowsABike) {
    const Yard yard(bike);
    Yard::bones[rightHand] = {.y = 0.2F, .z = 0.4F};
    Yard::bones[rightFoot] = {.y = 0.9F, .z = -0.3F};
    State kick(FakeMoves::punch, hit);
    CHECK(Yard::throws(Yard::park({.y = bike.y + 0.9F, .z = -0.5F}), kick));
}

TEST(aPunchInTheAirThrowsNothing) {
    const Yard yard(car);
    const Vehicle beside = Yard::park({.x = car.x + 0.6F});
    const Vehicle tooFar = Yard::park({.y = car.y + 1.2F});
    const Vehicle behind = Yard::park({.y = -car.y - 0.6F});
    State blow(FakeMoves::punch, hit);
    CHECK(!Yard::throws(beside, blow));
    CHECK(!Yard::throws(tooFar, blow));
    CHECK(!Yard::throws(behind, blow));
    CHECK_EQUAL(SetVelocity::count, 0);
}

TEST(aBatReachesFartherThanAFist) {
    const Yard yard(car);
    const Vehicle vehicle = Yard::park({.y = car.y + 1.3F});
    State punch(FakeMoves::punch, hit);
    CHECK(!Yard::throws(vehicle, punch));
    Yard::held = Weapon::BaseballBat;
    State swing(FakeMoves::punch, hit);
    CHECK(Yard::throws(vehicle, swing));
}

TEST(onlyBlowsThrowVehicles) {
    const Yard yard(car);
    const Vehicle vehicle = Yard::park({.y = car.y + 0.6F});
    State grab(FakeMoves::grab, hit);
    CHECK(!Yard::throws(vehicle, grab));
    State feint(FakeMoves::punch);
    CHECK(!Yard::throws(vehicle, feint));
    Yard::held = Weapon::Duke556;
    State withGun(FakeMoves::punch, hit);
    CHECK(!Yard::throws(vehicle, withGun));
}

TEST(oneBlowThrowsOnce) {
    constexpr int32_t flyFrames = 5;
    const Yard yard(car);
    const Vehicle vehicle = Yard::park({.y = car.y + 0.6F});
    State blow(FakeMoves::punch, hit, 0.5F);
    CHECK(Yard::throws(vehicle, blow));
    CHECK_EQUAL(SetVelocity::count, flyFrames);
    blow.phase = 0.0F; /* the same punch again */
    CHECK(Yard::throws(vehicle, blow));
    CHECK_EQUAL(SetVelocity::count, flyFrames);
}

TEST(anExplosivePunchBlowsUpTheVehicleOnce) {
    using Explosion = test::Recorded<natives::pedExplosion>;
    const Yard yard(car);
    superPunch = false;
    explosivePunch = true;
    Explosion::use();
    State blow(FakeMoves::punch, hit);
    CHECK(Yard::throws(Yard::park({.y = car.y + 0.6F}), blow));
    test::frames(30);
    CHECK_EQUAL(Explosion::count, 1);
}
