#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstring>

using namespace ol;

namespace {

using Freeze = test::Recorded<natives::entityFreeze>;
using Place = test::Recorded<natives::entitySetPosition>;
using FocusClear = test::Recorded<natives::focusClear>;

constexpr size_t positionField = 0xd0;
constexpr size_t hiddenField = 0x14a;

alignas(8) uint8_t waypoint[0x200];
const void *waypointPointer = waypoint;

void start(const char *settings = nullptr) {
    test::start(settings);
    Freeze::use();
    Place::use();
    FocusClear::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 42.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::put(menu::addresses::waypoint, &waypointPointer);
    test::put(menu::values::waypointPosition, positionField);
    test::put(menu::values::waypointHidden, hiddenField);
    test::putRest(needs<Player::teleportNeeds>);
    waypoint[hiddenField] = 1;
}

void mark(float x, float y) {
    const float position[2] = {x, y};
    std::memcpy(waypoint + positionField, position, sizeof position);
    waypoint[hiddenField] = 0;
}

void openTeleport() {
    test::openMenu();
    CHECK(rows::choose("Teleport"));
}

Vec3 placedAt() {
    return Place::argument<Vec3>(2);
}

} // namespace

TEST(teleportsToTheGroundAtTheWaypoint) {
    start();
    mark(100.0F, -200.0F);
    openTeleport();
    CHECK(rows::choose("Teleport to waypoint"));
    test::frames(20);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(Place::args[0].u, fake::player.lo);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK_EQUAL(placedAt().y, -200.0F);
    CHECK_EQUAL(placedAt().z, 43.0F);
}

TEST(asksForAWaypoint) {
    start();
    openTeleport();
    CHECK(rows::choose("Teleport to waypoint"));
    CHECK(test::game.message.find("Set a waypoint") != std::string::npos);
    CHECK_EQUAL(Freeze::count, 0);
}

TEST(automaticTeleportGoesOncePerWaypoint) {
    start("auto_teleport=1");
    test::frames(30);
    CHECK_EQUAL(Place::count, 0);
    mark(5.0F, 6.0F);
    test::frames(100);
    CHECK_EQUAL(Place::count, 1);
    mark(7.0F, 8.0F);
    test::frames(100);
    CHECK_EQUAL(Place::count, 2);
}

TEST(teleportsBack) {
    start();
    openTeleport();
    CHECK(rows::choose("Teleport back"));
    CHECK(test::game.message.find("not teleported yet") != std::string::npos);
    mark(100.0F, -200.0F);
    CHECK(rows::choose("Teleport to waypoint"));
    test::frames(20);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK(rows::choose("Teleport back"));
    test::frames(20);
    CHECK_EQUAL(Place::count, 2);
    CHECK_EQUAL(placedAt().x, fake::playerPosition.x);
    CHECK_EQUAL(placedAt().z, fake::playerPosition.z);
}

TEST(savesPlaces) {
    start();
    openTeleport();
    CHECK(rows::choose("Saved locations"));
    CHECK(rows::choose("1: empty, X saves here"));
    CHECK(!test::shows("1: empty, X saves here"));
    CHECK(test::shows("2: empty, X saves here"));
    CHECK_EQUAL(Place::count, 0);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("place0_x") != std::string::npos);
}

TEST(namesAPlace) {
    start("place3_x=1000\nplace3_y=-2000\nplace3_z=300\n");
    fake::Keyboard::use();
    openTeleport();
    CHECK(rows::choose("Saved locations"));
    CHECK(rows::choose("Name the next one I choose"));
    CHECK(rows::choose("4: 100, -200"));
    CHECK_EQUAL(fake::Keyboard::opened, 1);
    fake::Keyboard::confirm("  Beach house");
    CHECK(test::shows(">4: Beach house<"));
    CHECK_EQUAL(Freeze::count, 0);
    CHECK(rows::choose("4: Beach house")); /* now it goes there */
    test::frames(200);
    CHECK_EQUAL(placedAt().x, 100.0F);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("place_name3=Beach house\n") != std::string::npos);
}

TEST(goesToTheSavedPositionAfterARestart) {
    start("");
    openTeleport();
    CHECK(rows::choose("Teleport to saved position"));
    CHECK_EQUAL(test::game.message, "Save a position first.");
    CHECK(rows::choose("Save current position"));
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    start(saved.c_str());
    openTeleport();
    CHECK(rows::choose("Teleport to saved position"));
    test::frames(200);
    CHECK(Freeze::count > 0);
    CHECK((placedAt() - fake::playerPosition).length() < 0.2F);
}

TEST(goesToAPlaceFromTheLastSession) {
    start("place3_x=1000\nplace3_y=-2000\nplace3_z=300\n");
    openTeleport();
    CHECK(rows::choose("Saved locations"));
    CHECK(rows::choose("4: 100, -200"));
    test::frames(200);
    CHECK(Place::count > 0);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK_EQUAL(placedAt().y, -200.0F);
}

TEST(namesASafeAfterItsPlace) {
    constexpr uint32_t boatworks = 0xeff26494;
    start();
    test::FakeTexts texts;
    texts.groups[test::FakeTexts::groupOf(boatworks)].put(3, boatworks, texts.plain);
    openTeleport();
    CHECK(rows::choose("Collectibles"));
    CHECK(rows::choose("Safes (37)"));
    CHECK(rows::choose("Buffalo (2007) (office)"));
    test::frames(20);
    CHECK_EQUAL(static_cast<int32_t>(placedAt().x), -6582);
    CHECK(rows::choose("Kingpin Bowling (office)")); /* without a text of the game */
}

TEST(listsAllThatLiesAround) {
    start();
    openTeleport();
    CHECK(rows::choose("Collectibles"));
    CHECK(rows::choose("Meteorites (304)"));
    CHECK(rows::choose("Meteorite 304"));
}

TEST(namesAJumpLikeTheGame) {
    constexpr uint32_t heathBank = 0xa509d3ac;
    start();
    test::FakeTexts texts;
    texts.groups[test::FakeTexts::groupOf(heathBank)].put(3, heathBank, texts.plain);
    openTeleport();
    CHECK(rows::choose("Jumps & sights"));
    CHECK(rows::choose("Base jumps (25)"));
    CHECK(rows::choose("Buffalo (2007)"));
    test::frames(20);
    CHECK_EQUAL(static_cast<int32_t>(placedAt().x), -795);
    CHECK(rows::choose("Vice Civic Center")); /* without a text of the game */
}
