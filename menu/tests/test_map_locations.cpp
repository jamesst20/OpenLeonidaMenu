#include "check.hpp"
#include "fake_marks.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;

constexpr uint32_t shop = 0x1234;

/* So far to the east of the player. */
Vec3 east(float distance) {
    return fake::playerPosition + Vec3{.x = distance};
}

void start() {
    test::start();
    Place::use();
    FakeMarks::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 42.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::putRest(needs<Player::teleportNeeds>);
}

void openTeleport() {
    test::openMenu();
    CHECK(rows::choose("Teleport"));
}

Vec3 placedAt() {
    test::frames(20);
    return Place::argument<Vec3>(2);
}

} // namespace

TEST(listsTheMarksByNameWithTheNearestFirst) {
    start();
    test::FakeTexts texts;
    const uint32_t bank = texts.add("Bank");
    const uint32_t bar = texts.add("Bar");
    const uint32_t sameBar = texts.add("Bar");
    FakeMarks::put(1, shop, bank, east(500.0F));
    FakeMarks::put(2, shop, bar, east(2500.0F));
    FakeMarks::put(3, shop, sameBar, east(100.0F));
    FakeMarks::put(4, shop, 0, east(1.0F));
    FakeMarks::put(5, markStyles::waypoint, bank, east(2.0F));
    openTeleport();
    CHECK(rows::choose("Nearest on the map"));
    CHECK(test::shows("100 m"));
    CHECK(test::shows("500 m"));
    CHECK(!test::shows("2 m"));

    CHECK(rows::select("Bar"));
    test::press(buttons::padRight);
    CHECK(test::shows("2.5 km"));
    test::press(buttons::cross);
    CHECK_EQUAL(placedAt().x, east(2500.0F).x);
    CHECK_EQUAL(placedAt().z, fake::playerPosition.z + 1.0F);
}

TEST(rowsKeepTheirMarkWhenTheGameChangesItsOwn) {
    start();
    test::FakeTexts texts;
    const uint32_t bank = texts.add("Bank");
    const uint32_t bar = texts.add("Bar");
    FakeMarks::put(1, shop, bank, east(500.0F));
    FakeMarks::put(2, shop, bar, east(100.0F));
    openTeleport();
    CHECK(rows::choose("Nearest on the map"));

    /* Another mark gets the slot, and then the same one moves. */
    FakeMarks::put(1, shop, bar, east(9000.0F));
    CHECK(rows::choose("Bank"));
    CHECK_EQUAL(placedAt().x, east(500.0F).x);
    FakeMarks::put(2, shop, bar, east(150.0F));
    CHECK(rows::choose("Bar"));
    CHECK_EQUAL(placedAt().x, east(150.0F).x);
}

TEST(mapWithoutMarksHasNoLocations) {
    start();
    openTeleport();
    CHECK(rows::choose("Nearest on the map"));
    CHECK(test::shows("on the map"));
}

TEST(goesToTheObjectiveThatTheGameLeadsTo) {
    start();
    FakeMarks::put(1, markStyles::objective, 0, east(50.0F));
    FakeMarks::put(2, markStyles::objective, 0, east(900.0F));
    openTeleport();
    CHECK(rows::choose("Teleport to objective"));
    CHECK_EQUAL(placedAt().x, east(50.0F).x);
    FakeMarks::followed = FakeMarks::number(2);
    CHECK(rows::choose("Teleport to objective"));
    CHECK_EQUAL(placedAt().x, east(900.0F).x);
}

TEST(theWaypointIsNoObjective) {
    start();
    FakeMarks::put(1, markStyles::waypoint, 0, east(50.0F));
    FakeMarks::followed = FakeMarks::number(1);
    openTeleport();
    CHECK(rows::choose("Teleport to objective"));
    CHECK(test::game.message.find("no objective") != std::string::npos);
    CHECK_EQUAL(Place::count, 0);
}

TEST(goesToTheNextMissionWithoutAnObjective) {
    start();
    FakeMarks::put(3, shop, 0, {.x = 70.0F, .y = 80.0F, .z = 0.0F});
    FakeMarks::followed = FakeMarks::number(3);
    openTeleport();
    CHECK(rows::choose("Teleport to objective"));
    CHECK_EQUAL(placedAt().x, 70.0F);
    CHECK_EQUAL(placedAt().z, 43.0F);
}
