#include "check.hpp"
#include "fake_street.hpp"
#include "rows.hpp"

#include <cstring>

/* People who come to attack the player. */

using namespace ol;

namespace {

using Street = FakeStreet;
using FlyAfter = test::Recorded<menu::natives::pedFlyAfter>;
using Freeze = test::Recorded<natives::entityFreeze>;

void openOtherPeds() {
    test::start();
    Street::use();
    FlyAfter::use();
    Freeze::use();
    test::putRest(needs<personNeeds, vehicleNeeds, Person::enterNeeds, Entity::moveNeeds, Vehicle::engineNeeds,
                        natives::pedAccuracy, natives::pedSetGroup, menu::natives::pedDriverSkill,
                        menu::natives::pedCombatFlag, menu::natives::pedCombatAbility, menu::natives::pedCombatMovement,
                        menu::natives::pedGroup, menu::natives::pedIgnoreEvents>);
    Street::addCar(); /* so that new ones have a number other than 0 */
    test::openMenu();
    CHECK(rows::choose("People"));
    CHECK(rows::choose("Enemies"));
}

} // namespace

TEST(attackersComeInAHelicopter) {
    openOtherPeds();
    CHECK(rows::choose("Attackers in a helicopter"));
    test::frames(60);
    CHECK_EQUAL(Street::next, 6);
    const Vehicle helicopter(Street::Entities::handle(1));
    const Person pilot = Street::person(2);
    CHECK(Street::isIn(pilot, helicopter, seats::driver));
    CHECK(Street::isIn(Street::person(4), helicopter, 1));

    /* The pilot follows the player, and the others shoot. */
    CHECK_EQUAL(FlyAfter::count, 1);
    CHECK_EQUAL(FlyAfter::args[0].u, pilot.handle().lo);
    CHECK_EQUAL(FlyAfter::args[2].u, Player::current().handle().lo);
    CHECK_EQUAL(Street::Attack::count, 3);

    /* It is held in the air until its rotor turns. */
    CHECK_EQUAL(Freeze::count, 1);
    CHECK_EQUAL(Freeze::args[2].u, 1);
    test::frames(600);
    CHECK_EQUAL(Freeze::count, 2);
    CHECK_EQUAL(Freeze::args[2].u, 0);

    CHECK(rows::choose("Remove attackers"));
    CHECK(Street::isGone(helicopter));
    CHECK(Street::isGone(pilot));
}

TEST(attackersDoNotAppearBehindAWall) {
    openOtherPeds();
    static int32_t rays;
    rays = 0;
    test::put(natives::rayStart, +[](NativeContext *context) { context->result[0].u = 1; });
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            const int32_t hit = ++rays < 4 ? 1 : 0;
            std::memcpy(context->args[1].p, &hit, sizeof hit);
            context->result[0].u = 2;
        });
    CHECK(rows::choose("Attackers on foot"));
    test::frame();
    CHECK_EQUAL(rays, 5); /* until one was free, and one to the ground */
}

TEST(nobodyGetsInAfterTheAttackersAreDeleted) {
    openOtherPeds();
    CHECK(rows::choose("Attackers in a helicopter"));
    for (int32_t i = 0; i < 60 && Street::next < 3; i++) {
        test::frame();
    }
    CHECK_EQUAL(Street::next, 3);
    CHECK(rows::choose("Remove attackers"));
    const int32_t made = Street::next;
    test::frames(60);
    CHECK_EQUAL(Street::next, made);
}

TEST(theLastHelicopterStaysWhenAnotherDoesNotLoad) {
    openOtherPeds();
    CHECK(rows::choose("Attackers in a helicopter"));
    test::frames(600);
    const Vehicle helicopter(Street::Entities::handle(1));
    test::Recorded<natives::modelLoaded>::result = 0;
    CHECK(rows::choose("Attackers in a helicopter"));
    test::frames(600);
    CHECK_EQUAL(test::game.message, "The helicopter did not load. Try again.");
    CHECK(!Street::isGone(helicopter));
    CHECK(rows::choose("Remove attackers"));
}

TEST(whoeverAppearsAheadStandsOnTheGround) {
    openOtherPeds();
    static int32_t rays;
    static Vec3 ground;
    static Vec3 place;
    rays = 0;
    ground = fake::playerPosition + Vec3{.y = 2.0F, .z = -3.0F};
    test::put(
        addresses::personCreate, +[](const detail::PersonOptions *options) -> uintptr_t {
            constexpr size_t positionField = 0x40;
            std::memcpy(&place, reinterpret_cast<const uint8_t *>(options) + positionField, 3 * sizeof(float));
            return 0;
        });
    test::put(natives::rayStart, +[](NativeContext *context) { context->result[0].u = 1; });
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            const int32_t hit = ++rays == 2 ? 1 : 0; /* no wall, and then the ground */
            std::memcpy(context->args[1].p, &hit, sizeof hit);
            std::memcpy(context->args[2].p, &ground, sizeof ground);
            context->result[0].u = 2;
        });
    CHECK(rows::choose("Put a sentry here"));
    test::frames(5);
    CHECK_EQUAL(rays, 2);
    CHECK_EQUAL(place.z, ground.z + 1.0F);
}
