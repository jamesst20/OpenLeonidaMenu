#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using Freeze = test::Recorded<natives::entityFreeze>;
using Place = test::Recorded<natives::entityMove>;
using Focus = test::Recorded<natives::sceneFocus>;
using Load = test::Recorded<natives::sceneLoad>;
using VehicleOf = test::Recorded<natives::pedVehicle>;

constexpr Vec3 target = {.x = 100.0F, .y = -200.0F, .z = 60.0F};

bool isWorldLoaded;
float ground;

void start() {
    test::start();
    Freeze::use();
    Place::use();
    Focus::use();
    Load::use();
    VehicleOf::use();
    isWorldLoaded = false;
    ground = 42.0F;
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            if (isWorldLoaded) {
                std::memcpy(context->args[3].p, &ground, sizeof ground);
                context->result[0].u = 1;
            }
        });
}

Vec3 placedAt() {
    return Place::argument<Vec3>(2);
}

} // namespace

TEST(seatsThePlayerAndLetsGoWhenItFails) {
    using Seat = test::Recorded<natives::pedSeat>;
    using Clear = test::Recorded<natives::pedClearTasks>;
    using Cars = test::FakeEntities<2>;
    start();
    Cars::use(EntityKind::Vehicle);
    Cars::set(0, 0x100, 1);
    Seat::use();
    Clear::use();
    using Health = test::Recorded<natives::entityHealth>;
    Health::use();
    Health::result = 200;
    const Vehicle car(Cars::handle(0));

    Player::current().enter(car);
    test::frames(3);
    CHECK_EQUAL(Seat::count, 0); /* the vehicle is new */
    test::frames(9);
    CHECK_EQUAL(Seat::count, 2); /* asks again */
    CHECK_EQUAL(Seat::args[2].u, Cars::firstHandle);
    CHECK_EQUAL(Seat::args[4].i, seats::driver);
    test::put(
        natives::pedVehicle, +[](NativeContext *context) {
            context->result[0].u = Cars::handle(0).lo;
            context->result[1].u = Cars::handle(0).hi;
        });
    test::frames(200);
    CHECK_EQUAL(Seat::count, 2);
    CHECK_EQUAL(Clear::count, 0); /* what the player does in it is left alone */

    VehicleOf::use();
    Player::current().enter(car);
    test::frames(200);
    CHECK_EQUAL(Clear::count, 1); /* free again, once */
    CHECK_EQUAL(Clear::args[2].i, 0);
    CHECK_EQUAL(Clear::args[3].i, 0);
    CHECK(Seat::count > 10 && Seat::count < 40);
    const int32_t before = Seat::count;
    test::frames(100);
    CHECK_EQUAL(Seat::count, before);
}

TEST(teleportsToTheGround) {
    start();
    CHECK(Player::teleport(target, Arrival::Ground));
    CHECK(!Player::teleport(target)); /* one at a time */
    CHECK_EQUAL(Freeze::args[2].u, 1);
    CHECK_EQUAL(Place::count, 1); /* there at once, over the ground, so that the world loads */
    CHECK_EQUAL(placedAt().z, 90.0F);
    test::frames(30);
    CHECK_EQUAL(Place::count, 1);
    CHECK(Player::isTeleporting());

    isWorldLoaded = true;
    test::frame();
    CHECK_EQUAL(Place::count, 2);
    CHECK_EQUAL(Place::args[0].u, fake::player.lo);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK_EQUAL(placedAt().y, -200.0F);
    CHECK_EQUAL(placedAt().z, 43.0F);
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK_EQUAL(Focus::count + Load::count, 0); /* they make the game stand still */
    CHECK(!Player::isTeleporting());
}

TEST(teleportsToAnExactPosition) {
    start();
    isWorldLoaded = true;
    CHECK(Player::teleport(target));
    test::frames(20);
    CHECK_EQUAL(placedAt().z, 60.0F);
}

TEST(takesTheVehicleAlong) {
    start();
    VehicleOf::result = 0x101;
    isWorldLoaded = true;
    CHECK(Player::teleport(target));
    test::frames(20);
    CHECK_EQUAL(Place::args[0].u, 0x101);
}

TEST(doesNotWaitForeverForTheGround) {
    start();
    CHECK(Player::teleport(target, Arrival::Ground));
    test::frames(610);
    CHECK_EQUAL(Place::count, 5); /* there, three more heights, and back */
    CHECK_EQUAL(placedAt().x, fake::playerPosition.x);
    CHECK_EQUAL(placedAt().z, fake::playerPosition.z);
    CHECK(!Player::isTeleporting());
}

TEST(triesHigherWhenTheWorldDoesNotLoad) {
    start();
    CHECK(Player::teleport(target, Arrival::Ground));
    CHECK_EQUAL(placedAt().z, 90.0F);
    test::frames(160);
    CHECK_EQUAL(placedAt().z, 150.0F);
    CHECK_EQUAL(Freeze::args[2].u, 1); /* held in the air */
    isWorldLoaded = true;
    test::frame();
    CHECK_EQUAL(placedAt().z, 43.0F);
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK(!Player::isTeleporting());
}

TEST(standsOnAFloorFurtherDown) {
    start();
    isWorldLoaded = true;
    ground = 59.0F;
    CHECK(Player::teleport(target, Arrival::OnFloor));
    test::frames(20);
    CHECK_EQUAL(placedAt().z, 60.0F); /* the position itself */
    CHECK(!Player::isTeleporting());

    ground = 56.1F; /* as at a statue that was seen on a console */
    CHECK(Player::teleport(target, Arrival::OnFloor));
    test::frames(60);
    CHECK(Player::isTeleporting()); /* a nearer floor may still load */
    test::frames(40);
    CHECK(!Player::isTeleporting());
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK(__builtin_fabsf(placedAt().z - 57.1F) < 0.01F);
    CHECK_EQUAL(Freeze::args[2].u, 0);
}

TEST(goesOutsideWhenThereIsNoFloor) {
    start();
    isWorldLoaded = true;
    ground = 10.0F; /* far below */
    CHECK(Player::teleport(target, Arrival::OnFloor));
    CHECK_EQUAL(Place::count, 1); /* there at once, so that the floor loads */
    test::frames(310);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK_EQUAL(placedAt().z, 11.0F);
    CHECK(!Player::isTeleporting());

    isWorldLoaded = false; /* nothing at all there */
    CHECK(Player::teleport(target, Arrival::OnFloor));
    test::frames(710);
    CHECK_EQUAL(placedAt().x, fake::playerPosition.x);
    CHECK(test::game.help.find("nothing to stand on") != std::string::npos);
    CHECK(!Player::isTeleporting());
}

TEST(goesAlongTheGround) {
    constexpr float slope = 0.4F;
    constexpr Vec3 start = {.x = 10.0F, .z = 5.0F}; /* the middle of a person */
    static float cliff;
    cliff = 1000.0F;
    test::start();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            Vec3 from;
            std::memcpy(&from, context->args, sizeof from);
            const float height = from.x > cliff ? -80.0F : from.x * slope;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = height <= from.z ? 1 : 0;
        });
    const Vec3 up = alongGround(start, {.x = 6.0F});
    CHECK(__builtin_fabsf(up.x - 16.0F) < 0.01F);
    CHECK(__builtin_fabsf(up.z - (16.0F * slope)) < 0.01F);

    const Vec3 down = alongGround(start, {.x = -6.0F});
    CHECK(__builtin_fabsf(down.z - (4.0F * slope)) < 0.01F);

    cliff = 13.0F;
    CHECK(alongGround(start, {.x = 6.0F}).z > 4.0F); /* not to the bottom */

    const Vec3 inTheAir = alongGround({.x = 10.0F, .z = 50.0F}, {.x = 6.0F});
    CHECK_EQUAL(inTheAir.z, 50.0F);
}

namespace {

/* A building of 60 by 60 m around the target, 30 m high, with a lower part to the east and another building to the
 * north of it. The street goes up to the west. */
struct Town {
    float half = 30.0F;
    float street = 5.0F;
    float slope = 0.0F;
    float seen = 1000.0F; /* how far the world is loaded */
};
Town town;
int32_t looks;

float townHeight(const Vec3 &place) {
    const float x = place.x - target.x;
    const float y = place.y - target.y;
    const float street = town.street - (x * town.slope);
    if (town.half == 0.0F) {
        return street;
    }
    const bool isTower = __builtin_fabsf(x) < town.half && __builtin_fabsf(y) < town.half;
    const bool isAnnex = x >= town.half && x < town.half + 20.0F && __builtin_fabsf(y) < town.half;
    const bool isOther = y > town.half + 6.0F && y < 120.0F;
    return isTower ? town.street + 30.0F : isAnnex ? town.street + 10.0F : isOther ? town.street + 20.0F : street;
}

void startTown(const Town &with) {
    start();
    town = with;
    looks = 0;
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            Vec3 from;
            std::memcpy(&from, context->args, sizeof from);
            looks++;
            if ((from - target).horizontalLength() < town.seen) {
                const float height = townHeight(from);
                std::memcpy(context->args[3].p, &height, sizeof height);
                context->result[0].u = 1;
            }
        });
    CHECK(Player::teleport(target, Arrival::Beside));
    int32_t most = 0;
    for (int32_t i = 0; i < 400 && Player::isTeleporting(); i++) {
        const int32_t before = looks;
        test::frame();
        most = looks - before > most ? looks - before : most;
    }
    CHECK(!Player::isTeleporting());
    CHECK(most <= 21); /* not too much in one frame */
    CHECK_EQUAL(Freeze::args[2].u, 0);
}

} // namespace

TEST(landsBesideABuilding) {
    startTown({});
    Vec3 way = placedAt() - target;
    CHECK(__builtin_fabsf(placedAt().z - 6.0F) < 0.01F);
    CHECK(way.horizontalLength() > 40.0F && way.horizontalLength() < 80.0F); /* off the roof, with a view of it */
    CHECK(test::game.help.find("m ") != std::string::npos);

    startTown({.slope = 0.2F}); /* a hill is not a wall */
    way = placedAt() - target;
    CHECK(__builtin_fabsf(placedAt().z - 1.0F - townHeight(placedAt())) < 0.01F);
    CHECK(placedAt().z < 25.0F && way.horizontalLength() > 40.0F && way.horizontalLength() < 80.0F);
}

TEST(landsInTheMiddleWithoutABuilding) {
    for (const float slope : {0.0F, 0.3F}) {
        startTown({.half = 0.0F, .slope = slope});
        CHECK_EQUAL(placedAt().x, target.x);
        CHECK_EQUAL(placedAt().y, target.y);
        CHECK_EQUAL(placedAt().z, 6.0F);
    }
}

TEST(landsOnTheRoofWhenThereIsNoStreet) {
    startTown({.seen = 20.0F}); /* only the roof is loaded, so it looks like the ground */
    CHECK_EQUAL(placedAt().z, 36.0F);
    startTown({.street = 0.0F}); /* water all around, only the roofs are dry */
    CHECK(placedAt().z > 10.0F);
}
