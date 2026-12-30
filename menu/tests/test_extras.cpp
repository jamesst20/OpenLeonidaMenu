#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "settings/settings.hpp"
#include "vehicle/car_weapons.hpp"
#include "vehicle/carry.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>

/* What the player's vehicle carries, fires and shines. */

using namespace ol;

namespace {

using Attach = test::Recorded<menu::natives::entityAttach>;
using Detach = test::Recorded<menu::natives::entityDetach>;
using Attached = test::Recorded<menu::natives::entityAttached>;
using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using Move = test::Recorded<natives::entityMove>;
using Freeze = test::Recorded<natives::entityFreeze>;
using Light = test::Recorded<menu::natives::light>;
using Bullet = test::Recorded<menu::natives::bullet>;
using Burn = test::Recorded<menu::natives::entityBurn>;
using Explosion = test::Recorded<natives::pedExplosion>;
using Cars = test::FakeEntities<2>;

constexpr int32_t own = 0;
constexpr int32_t other = 1;

constexpr size_t archetypeField = 0x20;
constexpr size_t rightField = 0x40;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;
constexpr size_t boundsField = 0x30; /* of a model */

alignas(8) uint8_t archetypes[2][0x80];
bool isDriving;
int32_t driven; /* which one */
Handle parent;
float height;
bool rayHits;
Entity target; /* what a ray meets */

void answerVehicle(NativeContext *context) {
    const Handle vehicle = isDriving ? Cars::handle(driven) : Handle();
    std::memcpy(context->result, &vehicle, sizeof vehicle);
}

void rayResult(NativeContext *context) {
    const int32_t hit = rayHits ? 1 : 0;
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[4].p, &target.handle(), sizeof(Handle));
    context->result[0].u = 2;
}

/* All stand at the same place and look to the north. */
void park(int32_t slot, const Vec3 &least, const Vec3 &most) {
    const Vec3 bounds[] = {least, most};
    std::memcpy(archetypes[slot] + boundsField, bounds, sizeof bounds);
    Cars::set(slot, archetypeField, static_cast<const uint8_t *>(archetypes[slot]));
    Cars::set(slot, fake::kindField, EntityKind::Vehicle);
    Cars::set(slot, rightField, Vec3{.x = 1.0F});
    Cars::set(slot, fake::forwardField, Vec3{.y = 1.0F});
    Cars::set(slot, placeField, fake::playerPosition);
}

void openPage(const char *page = nullptr) {
    test::start();
    Attach::use();
    Detach::use();
    Attached::use();
    SetVelocity::use();
    Light::use();
    Bullet::use();
    Burn::use();
    Explosion::use();
    Cars::use(EntityKind::Vehicle);
    test::put(natives::pedVehicle, answerVehicle);
    test::put(natives::lastVehicle, answerVehicle);
    test::put(
        natives::entityPosition, +[](NativeContext *context) {
            std::memcpy(context->result, &fake::playerPosition, sizeof fake::playerPosition);
        });
    test::put(natives::rayResult, rayResult);
    test::put(natives::entityHeight, +[](NativeContext *context) { context->result[0].f = height; });
    test::put(
        menu::natives::entityAttachedTo,
        +[](NativeContext *context) { std::memcpy(context->result, &parent, sizeof parent); });
    test::put(menu::addresses::weaponFind, +[](Weapon /*weapon*/) { return uintptr_t{1}; });
    test::put(values::entityKind, fake::kindField);
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityRight, rightField);
    test::put(values::entityForward, fake::forwardField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::putRest(needs<carry::needed, carWeapons::needed>);
    park(own, {.x = -1.0F, .y = -2.0F, .z = -0.5F}, {.x = 1.0F, .y = 2.5F, .z = 1.0F});
    park(other, {.x = -1.0F, .y = -2.0F, .z = -0.75F}, {.x = 1.0F, .y = 3.0F, .z = 0.75F});
    isDriving = true;
    driven = own;
    parent = {};
    height = 0.5F;
    rayHits = false;
    target = {};
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    if (page) {
        CHECK(rows::choose(page));
    }
}

void press(uint32_t button, int32_t times) {
    for (int32_t i = 0; i < times; i++) {
        test::press(button);
    }
}

void fireFlare() {
    constexpr int32_t flare = 5;
    static int32_t waitFrames; /* the menu remembers when an earlier test fired */
    waitFrames += 30;
    CHECK(rows::select("Vehicle weapons"));
    press(buttons::padRight, flare);
    test::frames(waitFrames);
    test::frame(buttons::r3);
    press(buttons::padLeft, flare);
}

/* Of the vehicle that is carried. */
Vec3 offset() {
    constexpr int32_t place = 5;
    return Attach::argument<Vec3>(place);
}

bool isNear(float value, float expected) {
    constexpr float tolerance = 0.01F;
    return value > expected - tolerance && value < expected + tolerance;
}

} // namespace

TEST(carriesTheNearestCar) {
    openPage();
    CHECK(rows::select("Carry the nearest vehicle"));
    press(buttons::padRight, 1);
    test::frame();
    CHECK_EQUAL(Attach::count, 0);
    CHECK_EQUAL(SetVelocity::args[0].u, Cars::handle(other).lo);

    press(buttons::padRight, 1); /* on the roof */
    test::frame();
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Attach::args[0].u, Cars::handle(other).lo);
    CHECK_EQUAL(Attach::args[2].u, Cars::handle(own).lo);
    CHECK(isNear(offset().z, 1.8F));
    const int32_t before = SetVelocity::count;

    press(buttons::padRight, 1); /* behind */
    test::frame();
    CHECK_EQUAL(Detach::count, 1);
    CHECK_EQUAL(Attach::count, 2);
    CHECK(isNear(offset().y, -5.8F));
    CHECK(isNear(offset().z, 0.3F));
    CHECK_EQUAL(SetVelocity::count, before);

    press(buttons::padRight, 1); /* off */
    test::frame();
    CHECK_EQUAL(Detach::count, 2);
    CHECK_EQUAL(Detach::args[0].u, Cars::handle(other).lo);
}

TEST(needsAVehicleToCarryACarOn) {
    openPage();
    isDriving = false;
    CHECK(rows::select("Carry the nearest vehicle"));
    press(buttons::padLeft, 1); /* the last one */
    test::frame();
    CHECK_EQUAL(Attach::count, 0);
    isDriving = true;
    test::frame();
    CHECK_EQUAL(Attach::count, 0); /* it went off by itself */
}

TEST(dropsACarFromAnEarlierStart) {
    openPage();
    carry::reset();
    parent = Cars::handle(own);
    Attached::result = 1;
    test::frame();
    CHECK_EQUAL(Detach::count, 1);
    CHECK_EQUAL(Detach::args[0].u, Cars::handle(other).lo);
    test::frame();
    CHECK_EQUAL(Detach::count, 1);
}

TEST(holdsAFrozenVehicleInPlace) {
    static Vec3 place;
    place = fake::playerPosition;
    openPage();
    Move::use();
    Freeze::use();
    test::putRest(needs<natives::entitySpin, natives::entityVelocity>);
    test::put(
        natives::entityPosition, +[](NativeContext *context) { std::memcpy(context->result, &place, sizeof place); });
    CHECK(rows::choose("Freeze vehicle"));
    test::frame();
    CHECK_EQUAL(Freeze::args[2].u, 1);
    CHECK_EQUAL(Move::count, 0);

    place.x += 0.1F; /* the engine */
    test::frame();
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(Move::argument<Vec3>(2).x, fake::playerPosition.x);

    place.x += 50.0F; /* a teleport */
    test::frame();
    CHECK_EQUAL(Move::count, 1);

    CHECK(rows::choose("Freeze vehicle"));
    test::frame();
    SetVelocity::count = 0;
    place.x += 0.1F;
    test::frame();
    CHECK_EQUAL(Move::count, 1);
    CHECK_EQUAL(SetVelocity::count, 0);
}

TEST(firesAMachineGun) {
    constexpr int32_t weaponPlace = 6;
    openPage();
    CHECK(rows::select("Vehicle weapons"));
    press(buttons::padRight, 1);
    test::frame();
    CHECK_EQUAL(Bullet::count, 0);
    for (int32_t i = 0; i < 9; i++) {
        test::frame(buttons::r3);
    }
    CHECK_EQUAL(Bullet::count, 3);
    CHECK_EQUAL(Bullet::args[weaponPlace].u, static_cast<uint32_t>(Weapon::AdBM350));
    const auto from = Bullet::argument<Vec3>(0);
    const auto to = Bullet::argument<Vec3>(2);
    CHECK(from.y > fake::playerPosition.y + 2.5F);
    CHECK(to.y > from.y + 100.0F);
    press(buttons::padLeft, 1);
}

TEST(burnsAFlareOnTheGround) {
    constexpr int32_t enoughFrames = 400;
    openPage();
    fireFlare();
    CHECK(Light::count > 0);
    rayHits = true;
    test::frame();
    const int32_t before = Light::count;
    test::frame();
    CHECK_EQUAL(Light::count, before + 1);
    CHECK_EQUAL(Burn::count, 0);
    test::frames(enoughFrames);
    const int32_t after = Light::count;
    test::frame();
    CHECK_EQUAL(Light::count, after);
    CHECK_EQUAL(Explosion::count, 0);
}

TEST(setsFireToWhatAFlareHits) {
    openPage();
    fireFlare();
    rayHits = true;
    target = Cars::entity(other);
    test::frames(2);
    CHECK_EQUAL(Burn::count, 1);
    CHECK_EQUAL(Burn::args[0].u, Cars::handle(other).lo);
    const int32_t after = Light::count;
    test::frame();
    CHECK_EQUAL(Light::count, after);
}

TEST(dropsBombsFromHighUpOnly) {
    openPage();
    CHECK(rows::select("Vehicle weapons"));
    press(buttons::padLeft, 1); /* the last one */
    rayHits = true;
    test::frame(buttons::r3);
    test::frames(20);
    CHECK_EQUAL(Explosion::count, 0);
    height = 100.0F;
    test::frame(buttons::r3);
    test::frames(2);
    CHECK_EQUAL(Explosion::count, 1);
    press(buttons::padRight, 1);
}

TEST(shinesInEveryColour) {
    constexpr int32_t sides = 4;
    const auto shade = [] { return std::array{Light::args[2].u, Light::args[3].u, Light::args[4].u}; };
    openPage("Doors, lights & seats");
    CHECK(rows::select("Rainbow neon"));
    test::frame();
    CHECK_EQUAL(Light::count, 0);
    press(buttons::padLeft, 1); /* fast */
    const int32_t before = Light::count;
    test::frame();
    CHECK_EQUAL(Light::count, before + sides);
    const auto first = shade();
    test::frames(5);
    CHECK(shade() != first);
    press(buttons::padRight, 1);
    const int32_t after = Light::count;
    test::frame();
    CHECK_EQUAL(Light::count, after);
}

TEST(leavesTheLightSwitchToThePlayer) {
    using Lights = test::Recorded<menu::natives::vehicleSetLights>;
    using FullBeam = test::Recorded<menu::natives::vehicleSetFullBeam>;
    constexpr int32_t state = 2; /* after the two parts of the vehicle */
    openPage("Doors, lights & seats");
    Lights::use();
    FullBeam::use();
    CHECK(rows::select("Lights"));
    press(buttons::padRight, 3);
    test::frame();
    CHECK_EQUAL(Lights::args[state].i, 2);
    CHECK_EQUAL(FullBeam::args[state].i, 1);
    const int32_t before = Lights::count;
    test::frames(200);
    CHECK_EQUAL(Lights::count, before);
    driven = other; /* the car before it gets its own lights back */
    test::frame();
    CHECK_EQUAL(Lights::count, before + 2);
    CHECK_EQUAL(Lights::args[0].u, Cars::handle(other).lo);
    switchAllOff();
    test::frame();
}

TEST(disablingAllModsGivesTheLightsBack) {
    using Lights = test::Recorded<menu::natives::vehicleSetLights>;
    constexpr int32_t state = 2; /* after the two parts of the vehicle */
    openPage("Doors, lights & seats");
    Lights::use();
    test::Recorded<menu::natives::vehicleSetFullBeam>::use();
    CHECK(rows::select("Lights"));
    press(buttons::padRight, 1);
    test::frame();
    CHECK_EQUAL(Lights::args[state].i, 1);
    switchAllOff();
    test::frame();
    CHECK_EQUAL(Lights::args[state].i, 0); /* as the game wants them */
}

TEST(letsGoOfTheCarThatThePlayerGetsIn) {
    openPage();
    CHECK(rows::select("Carry the nearest vehicle"));
    press(buttons::padRight, 1);
    test::frame();
    CHECK_EQUAL(SetVelocity::args[0].u, Cars::handle(other).lo);
    driven = other;
    const int32_t before = SetVelocity::count;
    test::frames(3);
    CHECK_EQUAL(SetVelocity::count, before); /* it would pull itself up, ever faster */
    CHECK_EQUAL(carry::mode, 0);
}

TEST(neverAttachesACarToItself) {
    openPage();
    CHECK(rows::select("Carry the nearest vehicle"));
    press(buttons::padRight, 2); /* on the roof */
    test::frame();
    CHECK_EQUAL(Attach::count, 1);
    driven = other;
    press(buttons::padRight, 1); /* behind */
    test::frames(3);
    CHECK_EQUAL(Attach::count, 1);
    CHECK_EQUAL(Detach::args[0].u, Cars::handle(other).lo);
    carry::mode = 0;
    test::frame();
}

TEST(doesNotCarryTheCarThatHoldsThePlayers) {
    openPage();
    test::put(
        menu::natives::entityAttached,
        +[](NativeContext *context) { context->result[0].u = context->args[0].u == Cars::handle(own).lo ? 1 : 0; });
    parent = Cars::handle(other);
    CHECK(rows::select("Carry the nearest vehicle"));
    press(buttons::padRight, 2); /* on the roof */
    test::frames(2);
    CHECK_EQUAL(Attach::count, 0);
    carry::mode = 0;
    test::frame();
}
