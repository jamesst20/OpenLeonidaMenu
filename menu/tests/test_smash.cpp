#include "check.hpp"
#include "fake_fall.hpp"
#include "fake_road.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "self/self.hpp"

#include <cstring>

/* The player crashes down and throws everything around away. */

using namespace ol;

namespace {

using Road = FakeRoad;
using Street = FakeStreet;
using CanRagdoll = test::Recorded<menu::natives::pedCanRagdoll>;
using Wake = test::Recorded<natives::entityWake>;

constexpr float middle = 1.0F; /* of a person, above the ground */

Vec3 place; /* of the player */
bool isFrozen;
int32_t explosions;
float strongestDamage;

template <typename T> T argument(const NativeContext *context, int32_t first) {
    T value;
    std::memcpy(&value, &context->args[first], sizeof value);
    return value;
}

bool isAboutPlayer(const NativeContext *context) {
    return context->args[0].u == fake::player.lo;
}

/* On flat ground, with the menu on the page of the row. */
void start() {
    test::start();
    Road::use();
    test::putRest(needs<Entity::moveNeeds, Entity::velocityNeeds, nearbyNeeds, braceNeeds, natives::entityFreeze>);
    CanRagdoll::use();
    Wake::use();
    place = {.x = fake::playerPosition.x, .y = fake::playerPosition.y, .z = Road::groundHeight + middle};
    isFrozen = false;
    explosions = 0;
    strongestDamage = 0.0F;
    test::put(natives::frameTime, +[](NativeContext *context) { context->result[0].f = 1.0F / 30.0F; });
    test::put(
        natives::entityPosition, +[](NativeContext *context) {
            const uintptr_t object = Entity(argument<Handle>(context, 0)).object();
            const Vec3 answer = isAboutPlayer(context) ? place : memory::read<Vec3>(object + 0x70);
            std::memcpy(context->result, &answer, sizeof answer);
        });
    test::put(
        natives::entityMove, +[](NativeContext *context) {
            CHECK(isAboutPlayer(context));
            place = argument<Vec3>(context, 2);
        });
    test::put(natives::entityFreeze, +[](NativeContext *context) { isFrozen = context->args[2].u != 0; });
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            *static_cast<float *>(context->args[3].p) = Road::groundHeight;
            context->result[0].u = 1;
        });
    test::put(
        natives::explosion, +[](NativeContext *context) {
            explosions++;
            const auto damage = context->args[4].f;
            strongestDamage = damage > strongestDamage ? damage : strongestDamage;
        });
    test::openMenu();
}

Vec3 beside(float metres) {
    return place + Vec3{.x = metres};
}

} // namespace

TEST(aSmashEndsOnTheFeetExactlyOnTheGround) {
    start();
    CHECK(rows::choose("Smash"));
    CHECK(isFrozen);
    test::frames(10);
    CHECK(place.z > Road::groundHeight + 5.0F);
    test::frames(30);
    CHECK(!isFrozen);
    CHECK_EQUAL(place.z, Road::groundHeight + middle);
    CHECK_EQUAL(CanRagdoll::args[2].u, 0U);
    test::frames(60);
    CHECK_EQUAL(CanRagdoll::args[2].u, 1U); /* they can fall over again */
}

/* From 6.5 m on, the game lets them crash. */
TEST(theGameOnlySeesASmallFallDuringASmash) {
    constexpr float leastToCrash = 6.5F;
    start();
    CHECK(rows::choose("Smash"));
    test::frames(10);
    const float highest = place.z;
    FakeFall::from(highest);
    while (isFrozen) {
        test::frame();
        CHECK(FakeFall::start() - place.z < leastToCrash);
        CHECK(FakeFall::landingStart() - place.z < leastToCrash);
    }
    CHECK_EQUAL(place.z, Road::groundHeight + middle);
    CHECK(highest - place.z > leastToCrash);
}

TEST(aSmashThrowsCarsAndPeopleAway) {
    start();
    const Vehicle near = Street::addCar(beside(5.0F));
    const Vehicle far = Street::addCar(beside(-20.0F));
    const Vehicle outside = Street::addCar(beside(40.0F));
    const Person person = Street::addPerson(beside(10.0F));
    const Person driver = Street::addPerson(beside(5.0F));
    Street::sit(driver, near, seats::driver);
    CHECK(rows::choose("Smash"));
    test::frames(40);
    CHECK(Road::speedOf(near).x > 15.0F);
    CHECK(Road::speedOf(near).z > 5.0F);
    CHECK(Road::speedOf(far).x < -5.0F);
    CHECK(Road::speedOf(near).x > -Road::speedOf(far).x);
    CHECK_EQUAL(Road::speedOf(outside).length(), 0.0F);
    CHECK(Road::speedOf(person).x > 5.0F);
    CHECK_EQUAL(Road::speedOf(driver).length(), 0.0F); /* goes with the car */
    CHECK(Wake::count > 0);
    CHECK(explosions >= 2); /* the impact, and one that knocks the person over */
    CHECK(strongestDamage < 0.1F);
}

TEST(aSmashLetsGoOfAPlayerWhoDies) {
    start();
    CHECK(rows::choose("Smash"));
    test::frames(3);
    CHECK(isFrozen);
    test::Recorded<natives::entityHealth>::result = 0;
    test::frames(3);
    CHECK(!isFrozen);
    CHECK_EQUAL(explosions, 0);
}
