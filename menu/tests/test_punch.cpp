#include "check.hpp"
#include "fake_street.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "weapon/weapon.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* Punches that throw what they hit. */

using namespace ol;

namespace {

using SetVelocity = test::Recorded<natives::entitySetVelocity>;

Weapon held;

/* With Super punch on, next to a car. */
void standAtACar(Weapon weapon) {
    test::start();
    FakeStreet::use();
    SetVelocity::use();
    held = weapon;
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { std::memcpy(context->args[2].p, &held, sizeof held); });
    FakeStreet::addCar(fake::playerPosition + (Player::current().forward() * 2.0F));
    superPunch = true;
}

} // namespace

TEST(aPunchThrowsTheVehicleInFront) {
    standAtACar(Weapon::None);
    test::press(buttons::square);
    test::frame();
    CHECK(SetVelocity::count > 0);
    CHECK(SetVelocity::argument<Vec3>(2).length() > 20.0F);
    test::frames(30); /* until the flight is over */
    superPunch = false;
}

TEST(theButtonOfAPunchThrowsNothingWithAGunInTheHands) {
    standAtACar(Weapon::Duke556);
    test::press(buttons::square);
    test::frames(5);
    CHECK_EQUAL(SetVelocity::count, 0);
    superPunch = false;
}
