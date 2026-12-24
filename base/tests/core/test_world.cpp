#include "check.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

/* Entities, what is nearby, rays, movement and the numbers they need. */

using namespace ol;

namespace {

using SetVelocity = test::Recorded<natives::entitySetVelocity>;
using Move = test::Recorded<natives::entityMove>;
using RayStart = test::Recorded<natives::rayStart>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using LastVehicle = test::Recorded<natives::lastVehicle>;
using Cars = test::FakeEntities<4>;

/* Who made a vehicle. */
constexpr uint32_t street = 5;
constexpr uint32_t mission = 7;

bool blocked;
std::vector<uint64_t> visited;

void rayResult(NativeContext *context) {
    const int32_t hit = blocked ? 1 : 0;
    const Vec3 end = {1.0F, 2.0F, 3.0F};
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[2].p, &end, sizeof end);
    context->result[0].u = 2;
}

void entityVelocity(NativeContext *context) {
    const Vec3 velocity = {1.0F, 2.0F, 3.0F};
    std::memcpy(context->result, &velocity, sizeof velocity);
}

/* Metres to the east of the player. The game keeps positions within cells of 32 metres. */
void putCar(int32_t slot, float east, uint32_t origin) {
    struct Place {
        float x, y, z;
    };
    struct Cell {
        int16_t x, y;
    };
    constexpr float cellSize = 32.0F;
    const float x = fake::playerPosition.x + east;
    const float y = fake::playerPosition.y;
    const Cell cell = {.x = static_cast<int16_t>(x / cellSize), .y = static_cast<int16_t>(y / cellSize)};
    const Place place = {.x = x - (cellSize * static_cast<float>(cell.x)),
                         .y = y - (cellSize * static_cast<float>(cell.y)),
                         .z = fake::playerPosition.z};
    Cars::set(slot, 0x70, place);
    Cars::set(slot, 0x7c, cell);
    Cars::set(slot, 0xe8, origin << 18);
}

void start() {
    test::start();
    SetVelocity::use();
    Move::use();
    RayStart::use();
    PedVehicle::use();
    LastVehicle::use();
    Cars::use(EntityKind::Vehicle);
    test::put(natives::rayResult, rayResult);
    test::put(natives::entityVelocity, entityVelocity);
    test::put(values::entityPlace, 0x70);
    test::put(values::entityCell, 0x7c);
    test::put(values::entityOrigin, 0xe8);
    blocked = false;
    visited.clear();
}

void visitNear() {
    eachNear(EntityKind::Vehicle, 50.0F, [](const Entity &entity) { visited.push_back(entity.handle().lo); });
}

} // namespace

TEST(visitsWhatIsNear) {
    start();
    putCar(0, 10.0F, street);
    putCar(1, 100.0F, street);
    putCar(2, -45.0F, mission);
    visitNear();
    CHECK(visited == std::vector<uint64_t>({0x100, 0x102}));
    CHECK(Cars::entity(0).isStreetLife() && !Cars::entity(0).isFromMission());
    CHECK(Cars::entity(2).isFromMission() && !Cars::entity(2).isStreetLife());
}

TEST(leavesOutTheCarOfThePlayer) {
    start();
    putCar(0, 1.0F, street);
    putCar(1, 5.0F, street);
    PedVehicle::result = 0x100;
    visitNear();
    CHECK(visited == std::vector<uint64_t>({0x101}));
}

TEST(findsTheLastVehicle) {
    start();
    LastVehicle::result = 0x101;
    CHECK_EQUAL(Player::current().lastVehicle().object(), Cars::object(1));
    PedVehicle::result = 0x102;
    CHECK_EQUAL(Player::current().lastVehicle().object(), Cars::object(2));
}

TEST(aSwitchFollowsTheEntity) {
    static uint64_t lastOn;
    static uint64_t lastOff;
    static int32_t switches;
    bool on = false;
    EntitySwitch change(on, [](const Entity &entity, bool isOn) {
        (isOn ? lastOn : lastOff) = entity.handle().lo;
        switches++;
    });
    const Entity first({.lo = 1, .hi = 1});
    const Entity second({.lo = 2, .hi = 1});
    start();
    change.update(first);
    CHECK_EQUAL(switches, 0);
    on = true;
    change.update(first);
    change.update(first);
    CHECK_EQUAL(switches, 1);
    change.update(second);
    CHECK_EQUAL(lastOff, 1);
    CHECK_EQUAL(lastOn, 2);
    on = false;
    change.update(second);
    CHECK_EQUAL(lastOff, 2);
    CHECK_EQUAL(switches, 4);
}

TEST(aRayTellsWhatItHits) {
    const Vec3 to = {9.0F, 0.0F, 0.0F};
    RayEnd end;
    start();
    CHECK(castRay({}, to, RayKind::World, {}, end));
    CHECK(!end.hit);
    CHECK_EQUAL(end.position.x, 9.0F);
    blocked = true;
    CHECK(castRay({}, to, RayKind::World, {}, end));
    CHECK(end.hit);
    CHECK_EQUAL(end.position.z, 3.0F);
    test::remove(natives::rayStart);
    CHECK(!castRay({}, to, RayKind::World, {}, end));
}

TEST(movesUnlessSomethingIsInTheWay) {
    const Vec3 step = {0.0F, 0.0F, 2.0F};
    start();
    CHECK(Player::current().moveBy(step));
    CHECK_EQUAL(Move::argument<Vec3>(2).z, fake::playerPosition.z + 2.0F);
    blocked = true;
    CHECK(!Player::current().moveBy(step));
    CHECK_EQUAL(Move::count, 1);
}

TEST(acceleratesFromTheSpeedItHas) {
    start();
    Player::current().push({.y = 1.0F}, 5.0F);
    const Vec3 velocity = SetVelocity::argument<Vec3>(2);
    CHECK_EQUAL(velocity.x, 1.0F);
    CHECK_EQUAL(velocity.y, 7.0F);
    CHECK_EQUAL(velocity.z, 3.0F);
}

TEST(knowsHowLongAFrameTakes) {
    static float frameLength;
    start();
    CHECK_EQUAL(frameSeconds(), 1.0F / 30.0F);
    test::put(natives::frameTime, +[](NativeContext *context) { context->result[0].f = frameLength; });
    frameLength = 0.02F;
    CHECK_EQUAL(frameSeconds(), 0.02F);
    frameLength = 5.0F; /* after a loading screen */
    CHECK_EQUAL(frameSeconds(), 1.0F / 30.0F);
}

TEST(worksWithDirections) {
    constexpr Vec3 slope = {.x = 3.0F, .y = 0.0F, .z = 4.0F};
    CHECK_EQUAL(slope.normalized().x, 0.6F);
    CHECK_EQUAL(slope.normalized().z, 0.8F);
    CHECK_EQUAL(Vec3().normalized().length(), 0.0F);
    CHECK_EQUAL(slope.horizontal().length(), 3.0F);
    CHECK_EQUAL(slope.normalized().dot({.x = 1.0F}), 0.6F);
    CHECK_EQUAL(slope.dot({.y = 1.0F}), 0.0F);
}

TEST(worksWithAngles) {
    for (int32_t degrees = -720; degrees <= 720; degrees += 7) {
        const float angle = static_cast<float>(degrees) * degree;
        const float x = std::sin(angle);
        const float y = std::cos(angle);
        CHECK(std::abs(ol::sin(angle) - x) < 0.001F);
        CHECK(std::abs(ol::cos(angle) - y) < 0.001F);
        CHECK(withinTurn(angle) >= 0.0F && withinTurn(angle) <= fullTurn);
        const float difference = headingOf(-x, y) - angle;
        CHECK(std::abs(std::sin(difference)) < 0.001F && std::cos(difference) > 0.0F);
    }
    CHECK_EQUAL(headingOf(0.0F, 0.0F), 0.0F);
}

TEST(randomNumbersStayWithinTheirLimits) {
    constexpr Vec3 center = {100.0F, 200.0F, 5.0F};
    bool seen[5] = {};
    start();
    for (int32_t i = 0; i < 500; i++) {
        const int32_t number = randomBelow(5);
        CHECK(number >= 0 && number < 5);
        seen[number] = true;
        const float between = randomBetween(-2.0F, 3.0F);
        CHECK(between >= -2.0F && between <= 3.0F);
        const float distance = randomAround(center, 10.0F, 20.0F).distance(center);
        CHECK(distance > 9.99F && distance < 20.01F);
    }
    for (const bool wasSeen : seen) {
        CHECK(wasSeen);
    }
}
