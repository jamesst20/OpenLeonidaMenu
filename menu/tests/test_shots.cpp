#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

using Explosion = test::Recorded<natives::pedExplosion>;
using RayStart = test::Recorded<natives::rayStart>;

constexpr Vec3 cameraForward = {.y = 1.0F};

bool isShooting;
Vec3 wall;

void rayResult(NativeContext *context) {
    constexpr int32_t hit = 1;
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[2].p, &wall, sizeof wall);
    context->result[0].u = 2;
}

/* With a wall so many metres ahead. */
void openBullets(float distance) {
    test::start();
    Explosion::use();
    RayStart::use();
    test::put(menu::natives::pedShooting, +[](NativeContext *context) { context->result[0].u = isShooting ? 1 : 0; });
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(natives::rayResult, rayResult);
    test::put(addresses::cameraForward, &cameraForward);
    isShooting = false;
    wall = fake::playerPosition + Vec3{.y = distance};
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Bullets & damage"));
    CHECK(rows::select("Explosive bullets"));
    test::press(buttons::padRight);
}

} // namespace

TEST(explodesWhereThePlayerShoots) {
    openBullets(50.0F);
    CHECK_EQUAL(Explosion::count, 0);
    isShooting = true;
    test::frame();
    CHECK_EQUAL(Explosion::count, 1);
    CHECK_EQUAL(Explosion::args[5].f, 1.0F);
    CHECK_EQUAL(Explosion::argument<Vec3>(2).y, wall.y);
    test::press(buttons::padLeft);
}

TEST(doesNotBlowUpThePlayer) {
    openBullets(3.0F);
    isShooting = true;
    test::frame();
    CHECK_EQUAL(Explosion::count, 0);
    test::press(buttons::padLeft);
}
