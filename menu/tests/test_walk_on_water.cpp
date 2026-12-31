#include "check.hpp"
#include "core/spawn_abi.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/water.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <array>
#include <cstring>

/* The floor that nobody sees, on the water and in the air. */

using namespace ol;

namespace {

constexpr int32_t objectCount = 3; /* two for the floor and the magic carpet */

using Objects = test::FakeEntities<objectCount>;
using ModelLoaded = test::Recorded<natives::modelLoaded>;

constexpr size_t archetypeField = 0x20;
constexpr size_t rightField = fake::forwardField - 0x10;
constexpr size_t placeField = 0x70;
constexpr size_t numberField = 0x9c;
constexpr size_t modelField = 0x60;

constexpr Vec3 lowest = {.x = -1.5F, .y = -3.5F, .z = 0.0F};
constexpr Vec3 highest = {.x = 1.5F, .y = 3.5F, .z = 0.3F};
constexpr float feet = 1.0F;

alignas(16) uint8_t archetypes[objectCount][0x68];
Vec3 player;
Water water;
bool isAtSea;
float sea;
uint32_t nextNumber = 9; /* never the same again, as in the game */
int32_t made;
int32_t removed;
int32_t playerMoves;
int32_t floorMoves;
bool wereAllJumps;
uint8_t place; /* in the code of the game */

void put(int32_t slot, const Vec3 &at) {
    Objects::set(slot, placeField, std::array{at.x, at.y, at.z});
}

int32_t createObject(uintptr_t /*queue*/, const detail::PropOptions *request, const void *, const void *, void *,
                     detail::PropUnusedOptions) {
    constexpr size_t placeInRequest = 0x40;
    const auto *options = reinterpret_cast<const uint8_t *>(request);
    uint8_t *archetype = archetypes[made];
    std::memcpy(archetype + modelField, options + modelField, sizeof(uint64_t));
    std::memcpy(archetype + 0x30, &lowest, sizeof lowest);
    std::memcpy(archetype + 0x40, &highest, sizeof highest);
    Vec3 at;
    std::memcpy(&at, options + placeInRequest, sizeof at);
    Objects::set(made, archetypeField, static_cast<const uint8_t *>(archetype));
    Objects::set(made, numberField, nextNumber++);
    Objects::set(made, rightField, Vec3{.x = 1.0F});
    Objects::set(made, fake::forwardField, Vec3{.y = 1.0F});
    put(made, at);
    made++;
    return 0;
}

int32_t slotOf(const NativeContext *context) {
    for (int32_t slot = 0; slot < made; slot++) {
        if (context->args[0].u == Objects::handle(slot).lo) {
            return slot;
        }
    }
    return -1;
}

void answerPosition(NativeContext *context) {
    const int32_t slot = slotOf(context);
    const void *from = slot >= 0 ? reinterpret_cast<const void *>(Objects::object(slot) + placeField) : &player;
    std::memcpy(context->result, from, sizeof player);
}

void move(NativeContext *context) {
    constexpr int32_t jumpArgument = 5;
    const int32_t slot = slotOf(context);
    Vec3 to;
    std::memcpy(&to, &context->args[2], sizeof to);
    if (slot < 0) {
        player = to;
        playerMoves++;
        return;
    }
    put(slot, to);
    if (slot < 2) {
        floorMoves++;
        wereAllJumps = wereAllJumps && context->args[jumpArgument].u != 0;
    }
}

bool calmWater(NativeContext *context) {
    **reinterpret_cast<float **>(&context->args[2]) = sea;
    return isAtSea;
}

CodeHookBox::Request &request() {
    return test::game.host.shared->codeHooks.requests[0];
}

constexpr size_t countOfSteps = 0x148;
uint8_t footsteps[0x150];

CodeHook::Next stepOf(const void *person) {
    uint8_t part[0xb8] = {};
    const uint8_t *const partPointer = part;
    std::memcpy(part + 0xb0, &person, sizeof person);
    std::memcpy(footsteps + 0x40, &partPointer, sizeof partPointer);
    footsteps[countOfSteps] = 2;
    Registers registers = {.rdi = reinterpret_cast<uint64_t>(footsteps)};
    return reinterpret_cast<CodeHook::Routine *>(request().routine)(registers);
}

void open() {
    static const uint32_t objectQueue[8] = {0, 0, 0, 0, 0, 0, 0, 4};
    static const void *queuePointer = objectQueue;
    test::start();
    made = removed = playerMoves = floorMoves = 0;
    wereAllJumps = isAtSea = true;
    sea = 0.0F;
    player = {.x = 10.0F, .y = 20.0F, .z = -0.4F}; /* swims */
    water = {.unknown1 = {}, .flags = Water::isFloating, .unknown2 = {}, .depth = 1.0F};
    ModelLoaded::use();
    ModelLoaded::result = 1;
    Objects::use(EntityKind::Object);
    test::put(addresses::objectCreate, createObject);
    test::put(addresses::objectNumber, +[](uint32_t *number) { *number = 1; });
    test::put(addresses::objectQueue, &queuePointer);
    test::put(addresses::entityDelete, +[](uintptr_t /*object*/) { removed++; });
    test::put(values::entityArchetype, archetypeField);
    test::put(values::entityId, numberField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, 0x7c);
    test::put(values::archetypeModel, modelField);
    test::put(natives::entityPosition, answerPosition);
    test::put(natives::entityMove, move);
    test::put(
        menu::natives::calmWaterHeight,
        +[](NativeContext *context) { context->result[0].u = calmWater(context) ? 1 : 0; });
    test::put(menu::addresses::entityWater, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&water); });
    test::put(menu::addresses::footstepSounds, &place);
    test::putRest(needs<propNeeds, Entity::removeNeeds, Entity::velocityNeeds, natives::entityFreeze,
                        natives::entityVisible, menu::natives::entityCollision, Entity::turnNeeds>);
    test::openMenu();
    CHECK(rows::choose("Player"));
    CHECK(rows::choose("Powers"));
    CHECK(rows::choose("Fly & walk anywhere"));
}

void walkOnWater() {
    open();
    CHECK(rows::select("Walk on"));
    test::press(buttons::padRight);
    test::frames(20);
}

void walkAsAlways() {
    test::press(buttons::padLeft);
    test::frames(2);
}

} // namespace

TEST(isLiftedOutOfTheWaterOnce) {
    walkOnWater();
    CHECK_EQUAL(made, 2);
    CHECK_EQUAL(playerMoves, 1);
    CHECK_EQUAL(player.z, sea + feet);
    CHECK_EQUAL(water.flags, Water::isFloating | Water::isIgnored);
    CHECK_EQUAL(wereAllJumps, true);

    const int32_t moves = floorMoves;
    test::frames(20);
    CHECK_EQUAL(playerMoves, 1);
    CHECK_EQUAL(floorMoves, moves);
    walkAsAlways();
}

TEST(theFloorFollowsInFewSteps) {
    walkOnWater();
    const int32_t moves = floorMoves;
    for (int32_t i = 0; i < 90; i++) { /* 9 m along it */
        player.y += 0.1F;
        test::frame();
    }
    CHECK(floorMoves > moves);
    CHECK(floorMoves <= moves + 4);
    CHECK_EQUAL(wereAllJumps, true);
    CHECK_EQUAL(playerMoves, 1);
    walkAsAlways();
}

TEST(leavesTheWaterAloneOnLand) {
    walkOnWater();
    isAtSea = false;
    player.z = 3.0F;
    test::frames(2);
    CHECK_EQUAL(water.flags, Water::isFloating);
    CHECK_EQUAL(removed, 0); /* the floor waits below */
    CHECK_EQUAL(playerMoves, 1);
    walkAsAlways();
}

TEST(swimsAgainAfterWalkingOnWater) {
    walkOnWater();
    walkAsAlways();
    CHECK_EQUAL(removed, 2);
    CHECK_EQUAL(water.flags, Water::isFloating);
}

TEST(theFloorMakesNoSound) {
    walkOnWater();
    CHECK(request().state == CodeHookBox::State::Asked);
    CHECK(stepOf(test::game.player) == CodeHook::Next::Return);
    CHECK_EQUAL(footsteps[countOfSteps], 0);       /* they do not sound later either */
    CHECK(stepOf(&place) == CodeHook::Next::GoOn); /* somebody else */
    CHECK_EQUAL(footsteps[countOfSteps], 2);
    player.z = sea + 3.0F; /* jumps */
    test::frame();
    CHECK(stepOf(test::game.player) == CodeHook::Next::GoOn);
    player.z = sea + feet;
    test::frame();
    CHECK(stepOf(test::game.player) == CodeHook::Next::Return);
    walkAsAlways();
    CHECK(stepOf(test::game.player) == CodeHook::Next::GoOn);
}

TEST(theMagicCarpetMakesNoSoundEither) {
    open();
    CHECK(rows::choose("Magic carpet"));
    test::frames(30);
    CHECK_EQUAL(made, 3);
    CHECK_EQUAL(water.flags, Water::isFloating); /* it is not about the water */
    CHECK(stepOf(test::game.player) == CodeHook::Next::Return);
    CHECK(rows::choose("Magic carpet"));
    test::frames(2);
    CHECK_EQUAL(removed, 3);
}

TEST(theBoardTurnsWithThePlayer) {
    using Rotate = test::Recorded<natives::entityRotate>;
    open();
    Rotate::use();
    CHECK(rows::choose("Magic carpet"));
    test::frames(30);
    const Vec3 ahead = Player::current().forward();
    const Vec3 rotation = Rotate::argument<Vec3>(2);
    CHECK_EQUAL(rotation.x, -pi / 2.0F); /* with the fins down */
    CHECK_EQUAL(rotation.z, headingOf(ahead.x, ahead.y));
    CHECK(rows::choose("Magic carpet"));
    test::frames(2);
}

TEST(theMagicCarpetRisesFromTheGround) {
    open();
    player.z = 5.0F;
    CHECK(rows::choose("Magic carpet"));
    float before = 0.0F;
    float highestStep = 0.0F;
    for (int32_t i = 0; i < 90; i++) {
        test::frame();
        const float top = std::max(Objects::entity(0).position().z, Objects::entity(1).position().z) + highest.z;
        if (top > before) {
            player.z = std::max(player.z, top + feet); /* it carries them */
        }
        if (i > 20 && top - before > highestStep) {
            highestStep = top - before;
        }
        before = top;
    }
    CHECK_EQUAL(playerMoves, 0);
    CHECK(highestStep < 0.1F);
    CHECK(before > 4.99F && before < 5.01F); /* a metre above the ground at 4 */
    CHECK(rows::choose("Magic carpet"));
    test::frames(2);
}
