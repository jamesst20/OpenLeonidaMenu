#include "check.hpp"
#include "fake_natives.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"
#include "teleport/building_visit.hpp"

#include <cmath>
#include <cstring>

using namespace ol;

namespace {

using Freeze = test::Recorded<natives::entityFreeze>;
using Place = test::Recorded<natives::entitySetPosition>;
using FocusClear = test::Recorded<natives::focusClear>;
using Ready = test::Recorded<menu::natives::interiorReady>;

constexpr Vec3 place = {.x = -2658.6F, .y = -4197.6F, .z = 10.0F};
constexpr float farAway = 500.0F;
constexpr uint32_t slotSize = 0x150;

struct GameRoom {
    uint8_t unknown1[0x10] = {};
    Vec3 low;
    Vec3 high;
    uint8_t unknown2[0x40] = {};
};

/* A hall, turned by a quarter so that it goes to the north, with a small room. */
GameRoom rooms[] = {
    {.low = {.x = -12.0F, .y = -2.0F}, .high = {.x = 10.0F, .y = 2.0F, .z = 3.0F}},
    {.low = {.x = -12.0F, .y = -2.0F}, .high = {.x = -10.0F, .y = 2.0F, .z = 3.0F}},
    {.low = {.x = -10.0F, .y = -2.0F}, .high = {.x = 10.0F, .y = 2.0F, .z = 3.0F}},
};

struct {
    GameRoom *rooms;
    uint16_t count;
} roomList;

alignas(16) uint8_t plan[0x100];
alignas(16) uint8_t loaded[0x40];
alignas(16) uint8_t slots[2 * slotSize];

struct {
    uint8_t *slots;
    uint32_t stride;
    uint32_t size;
    uint32_t count;
} interiors;

const void *interiorsPointer = &interiors;

/* What the rays meet. */
struct World {
    float floor = place.z;
    bool hasCeiling = true;
    bool hasTable = true; /* in the middle of the hall */
};

World world;
Vec3 from;
Vec3 to;

template <typename T> void write(uint8_t *object, size_t field, const T &value) {
    std::memcpy(object + field, &value, sizeof value);
}

void rayStart(NativeContext *context) {
    std::memcpy(&from, context->args, sizeof from);
    std::memcpy(&to, &context->args[2], sizeof to);
    context->result[0].u = 1;
}

void rayResult(NativeContext *context) {
    constexpr float ceiling = place.z + 3.0F;
    constexpr float table = 0.9F;
    const bool isAtTable = world.hasTable && std::hypot(from.x - place.x, from.y - place.y) < 1.0F;
    Vec3 end = from;
    int32_t hit = 0;
    if (to.z < from.z) {
        end.z = world.floor + (isAtTable ? table : 0.0F);
        hit = to.z <= end.z ? 1 : 0;
    } else if (to.z > from.z) {
        end.z = ceiling;
        hit = world.hasCeiling && to.z >= ceiling ? 1 : 0;
    }
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[2].p, &end, sizeof end);
    context->result[0].u = 2;
}

void interiorAt(NativeContext *context) {
    Vec3 asked;
    std::memcpy(&asked, context->args, sizeof asked);
    context->result[0].i = asked.distance(place) < 1.0F ? (1 << 8) | 5 : 0;
}

void start() {
    test::start();
    Freeze::use();
    Place::use();
    FocusClear::use();
    Ready::use();
    Ready::result = 1;
    test::put(natives::rayStart, rayStart);
    test::put(natives::rayResult, rayResult);
    test::put(menu::natives::interiorAt, interiorAt);
    test::put(menu::addresses::interiors, &interiorsPointer);
    test::putRest(needs<BuildingVisit::needs>);
    world = {};

    const float half = std::sqrt(0.5F);
    uint8_t *const interior = &slots[slotSize];
    write(interior, 0x10, Vec3{.z = half, .w = half});
    write(interior, 0x20, place);
    write(interior, 0xc8, reinterpret_cast<uintptr_t>(loaded));
    write(loaded, 0x20, reinterpret_cast<uintptr_t>(plan));
    write(plan, 0xd8, reinterpret_cast<uintptr_t>(&roomList));
    roomList = {.rooms = rooms, .count = 3};
    interiors = {.slots = slots, .stride = slotSize, .size = 2, .count = 2};
}

Vec3 placedAt() {
    return Place::argument<Vec3>(2);
}

} // namespace

TEST(entersABuildingBesideTheFurniture) {
    start();
    BuildingVisit visit;
    CHECK(visit.start(place));
    CHECK(!visit.start(place));
    CHECK_EQUAL(Freeze::args[2].u, 1);
    CHECK_EQUAL(placedAt().z, place.z + 1.0F); /* so that the game loads the rooms */
    for (int32_t i = 0; i < 100 && visit.isRunning(); i++) {
        test::frame();
        visit.update();
    }
    CHECK(!visit.isRunning());
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK_EQUAL(FocusClear::count, 1);
    CHECK(placedAt().distance(place + Vec3{.y = 5.0F, .z = 1.0F}) < 0.01F);
}

TEST(entersACaveWithoutAnEvenFloor) {
    start();
    world = {.floor = place.z + 0.8F, .hasCeiling = false, .hasTable = false};
    BuildingVisit visit;
    CHECK(visit.start(place));
    for (int32_t i = 0; i < 100 && visit.isRunning(); i++) {
        test::frame();
        visit.update();
    }
    CHECK(!visit.isRunning());
    CHECK(placedAt().distance(place + Vec3{.z = 1.8F}) < 0.01F);
}

TEST(comesBackWhenThereIsNoPlaceToStand) {
    start();
    world.floor = place.z - farAway;
    BuildingVisit visit;
    CHECK(visit.start(place));
    test::frames(590);
    visit.update();
    CHECK(visit.isRunning());
    for (int32_t i = 0; i < 20 && visit.isRunning(); i++) {
        test::frame();
        visit.update();
    }
    CHECK(!visit.isRunning());
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK(placedAt().distance(fake::playerPosition) < 0.01F);
    test::frame();
    CHECK(test::game.message.find("cannot go in there") != std::string::npos);
}

TEST(letsThePlayerGoWhenAVisitIsCancelled) {
    start();
    BuildingVisit visit;
    visit.cancel();
    CHECK_EQUAL(FocusClear::count, 0);
    CHECK(visit.start(place));
    visit.cancel();
    CHECK(!visit.isRunning());
    CHECK_EQUAL(Freeze::args[2].u, 0);
    CHECK_EQUAL(FocusClear::count, 1);
    CHECK_EQUAL(Place::count, 1);
}

TEST(waitsUntilTheBuildingIsLoaded) {
    start();
    Ready::result = 0;
    BuildingVisit visit;
    CHECK(visit.start(place));
    for (int32_t i = 0; i < 200; i++) {
        test::frame();
        visit.update();
    }
    CHECK(visit.isRunning());
    CHECK_EQUAL(Place::count, 1);
}

TEST(goesIntoABuildingFromTheMenuAndBack) {
    start();
    test::openMenu();
    CHECK(rows::choose("Teleport"));
    CHECK(rows::choose("Inside buildings"));
    CHECK(rows::choose("Back outside"));
    CHECK_EQUAL(Place::count, 0);
    CHECK(rows::choose("Secret bases (14)"));
    CHECK(rows::choose("Abandoned site entrance"));
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Freeze::args[2].u, 1);
    test::frames(700);
    CHECK_EQUAL(Freeze::args[2].u, 0);
}
