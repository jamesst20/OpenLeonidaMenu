#include "check.hpp"
#include "core/spawn.hpp"
#include "fake_entities.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "spooner/made.hpp"

#include "ol/ol.hpp"

#include <array>
#include <cstring>

/* The page with everything that the menu put in the world. */

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;
using Move = test::Recorded<natives::entityMove>;
using Objects = test::FakeEntities<3>;

constexpr uint64_t cone = 0x3505fbfe0f42198f;
constexpr size_t archetypeField = 0x20;
constexpr size_t kindField = 0x30;
constexpr size_t placeField = 0x70;
constexpr size_t cellField = 0x7c;

std::array<uint64_t, 3> models;
std::array<int32_t, 3> deleted;
uint64_t attached;

struct Position {
    float x, y, z;
};

void put(int32_t slot, uint64_t model, float east) {
    models.at(static_cast<size_t>(slot)) = model;
    Objects::set(slot, archetypeField, &models.at(static_cast<size_t>(slot)));
    Objects::set(slot, kindField, EntityKind::Object);
    Objects::set(
        slot, placeField,
        Position{.x = fake::playerPosition.x + east, .y = fake::playerPosition.y, .z = fake::playerPosition.z});
}

/* The menu made the first two, and the third one was there already. */
void openPage() {
    test::start();
    Objects::use(EntityKind::Object);
    Place::use();
    Move::use();
    deleted = {};
    attached = 0;
    test::put(values::entityArchetype, archetypeField);
    test::put(values::archetypeModel, 0);
    test::put(values::entityKind, kindField);
    test::put(values::entityPlace, placeField);
    test::put(values::entityCell, cellField);
    test::put(
        addresses::entityDelete, +[](uintptr_t object) {
            for (int32_t slot = 0; slot < static_cast<int32_t>(deleted.size()); slot++) {
                deleted.at(static_cast<size_t>(slot)) += Objects::object(slot) == object ? 1 : 0;
            }
        });
    test::put(
        menu::natives::entityAttached,
        +[](NativeContext *context) { context->result[0].u = context->args[0].u == attached ? 1 : 0; });
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 42.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::putRest(needs<madeNeeds>);
    put(0, cone, 9.0F);
    put(1, 0x1234, 20.0F);
    put(2, cone, 5.0F);
    rememberMade(Objects::entity(0));
    rememberMade(Objects::entity(1));
    test::openMenu();
    CHECK(rows::choose("Objects & effects"));
}

} // namespace

TEST(listsWhatTheMenuMade) {
    openPage();
    CHECK(rows::choose("Everything I added"));
    CHECK(test::shows("Traffic cone (9 m)"));
    CHECK(test::shows("Object (20 m)"));
    CHECK(!test::shows("Traffic cone (5 m)"));
}

TEST(leavesOutPartsOfSomethingElse) {
    openPage();
    attached = Objects::handle(1).lo;
    CHECK(rows::choose("Everything I added"));
    CHECK(test::shows("Traffic cone (9 m)"));
    CHECK(!test::shows("Object (20 m)"));
}

TEST(goesToWhatTheMenuMade) {
    openPage();
    CHECK(rows::choose("Everything I added"));
    CHECK(rows::choose("Traffic cone (9 m)"));
    test::frames(20);
    CHECK_EQUAL(Place::argument<Vec3>(2).x, fake::playerPosition.x + 6.0F);
}

TEST(bringsAndDeletesWhatTheMenuMade) {
    openPage();
    CHECK(rows::choose("Everything I added"));
    CHECK(rows::select("Object (20 m)"));
    test::press(buttons::padRight);
    CHECK(test::shows("Bring here"));
    test::press(buttons::cross);
    CHECK_EQUAL(Move::args[0].u, Objects::handle(1).lo);
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK((deleted == std::array{0, 1, 0}));
}

TEST(asksBeforeItDeletesEverythingItMade) {
    openPage();
    CHECK(rows::choose("Everything I added"));
    CHECK(rows::choose("Remove all of them"));
    CHECK(test::shows(">Remove all of them?<"));
    CHECK(test::shows("in this list: 2."));
    CHECK((deleted == std::array{0, 0, 0}));
    CHECK(test::choose("Yes"));
    CHECK((deleted == std::array{1, 1, 0}));
}

TEST(saysWhenNothingWasMade) {
    openPage();
    forgetMade();
    CHECK(rows::choose("Everything I added"));
    CHECK(test::shows("added yet"));
}

TEST(nothingIsLeftForTheNextBuildButVehicles) {
    openPage();
    Objects::set(1, kindField, EntityKind::Vehicle);
    test::put(
        addresses::entityDelete, +[](uintptr_t object) {
            if (Objects::object(0) == object) {
                deleted[0]++;
                forgetMade();
                rememberMade(Objects::entity(1));
            }
        });
    test::game.host.shared->leave.isAsked = 1;
    test::frames(120);
    CHECK(test::game.host.shared->leave.stage == LeaveBox::Stage::Gone);
    CHECK((deleted == std::array{1, 0, 0}));
}
