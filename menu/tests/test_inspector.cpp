#include "check.hpp"
#include "fake_arrows.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* What the Inspector Menu tells about things in the world. */

using namespace ol;

namespace {

using RayStart = test::Recorded<natives::rayStart>;
using Health = test::Recorded<natives::entityHealth>;
using Velocity = test::Recorded<natives::entityVelocity>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Hold = test::Recorded<menu::natives::entityHold>;
using Objects = test::FakeEntities<3>;

constexpr Vec3 cameraForward = {.y = 1.0F};
constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;

struct Place {
    float x, y, z;
};

Entity aimed;
int32_t deleted;

void rayResult(NativeContext *context) {
    const int32_t hit = 1;
    std::memcpy(context->args[1].p, &hit, sizeof hit);
    std::memcpy(context->args[4].p, &aimed.handle(), sizeof(Handle));
    context->result[0].u = 2;
}

/* East of the player, who is in the first cell. */
void put(int32_t slot, EntityKind kind, float east) {
    Objects::set(slot, kindField, kind);
    Objects::set(slot, placeField,
                 Place{.x = fake::playerPosition.x + east, .y = fake::playerPosition.y, .z = fake::playerPosition.z});
}

void openInspector() {
    test::start();
    RayStart::use();
    Health::use();
    Velocity::use();
    PedVehicle::use();
    Hold::use();
    Objects::use(EntityKind::Object);
    FakeArrows::use();
    test::put(natives::rayResult, rayResult);
    test::put(
        natives::cameraPosition,
        +[](NativeContext *context) { std::memcpy(context->result, &fake::playerPosition, sizeof(Vec3)); });
    test::put(addresses::cameraForward, &cameraForward);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(addresses::entityDelete, +[](uintptr_t /*object*/) { deleted++; });
    test::putRest(needs<Entity::removeNeeds, natives::entityFreeze>);
    deleted = 0;
    aimed = {};
    Health::result = 250;
    test::openMenu();
    CHECK(rows::choose("Screen & sound"));
    CHECK(rows::choose("What I look at"));
}

} // namespace

TEST(tellsWhatIsAtTheCrosshair) {
    openInspector();
    CHECK(test::shows("-"));
    CHECK_EQUAL(FakeArrows::inAFrame(), 0);
    put(0, EntityKind::Object, 5.0F);
    aimed = Objects::entity(0);
    test::frames(2);
    CHECK_EQUAL(FakeArrows::inAFrame(), 1);
    CHECK(test::shows("Object"));
    CHECK(test::shows("250"));
    CHECK(rows::choose("Remove"));
    CHECK_EQUAL(deleted, 1);
}

TEST(leavesBuildingsAlone) {
    openInspector();
    put(0, EntityKind::None, 5.0F);
    aimed = Objects::entity(0);
    test::frames(2);
    CHECK(!test::shows("250"));
    CHECK(rows::choose("Remove"));
    CHECK_EQUAL(deleted, 0);
}

TEST(keepsWhatItFound) {
    openInspector();
    put(0, EntityKind::Object, 5.0F);
    put(1, EntityKind::Object, 5.0F);
    aimed = Objects::entity(0);
    test::frames(2);
    CHECK(rows::choose("Keep this one"));
    aimed = Objects::entity(1);
    test::frames(2);
    CHECK(rows::choose("Freeze"));
    CHECK_EQUAL(Hold::args[0].u, Objects::handle(0).lo);
    CHECK(rows::choose("Keep this one"));
    test::frames(2);
    CHECK(rows::choose("Let go"));
    CHECK_EQUAL(Hold::args[0].u, Objects::handle(1).lo);
    CHECK_EQUAL(Hold::args[2].u, 0);
}

TEST(findsTheNearestObject) {
    constexpr int32_t nearestObject = 3;
    openInspector();
    put(0, EntityKind::Object, 20.0F);
    put(1, EntityKind::Object, 5.0F);
    put(2, EntityKind::Object, 10.0F);
    CHECK(rows::select("Look at"));
    for (int32_t i = 0; i < nearestObject; i++) {
        test::press(buttons::padRight);
    }
    CHECK(rows::choose("Freeze"));
    CHECK_EQUAL(Hold::args[0].u, Objects::handle(1).lo);
    CHECK(rows::select("Look at"));
    for (int32_t i = 0; i < nearestObject; i++) {
        test::press(buttons::padLeft);
    }
}
