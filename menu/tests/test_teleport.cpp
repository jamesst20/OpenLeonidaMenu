#include "check.hpp"
#include "fake_keyboard.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"
#include "recorded.hpp"
#include "row_path_text.hpp"
#include "rows.hpp"
#include "teleport/locations.hpp"

#include "core/shortcuts.hpp"
#include "core/wheel_rows.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <string>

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

/* The ground is higher there, so only a ray from above meets it. */
TEST(teleportsForwardOntoAHill) {
    using Ray = test::Recorded<natives::rayStart>;
    start("teleport_distance=30");
    Ray::use();
    test::put(
        natives::rayResult, +[](NativeContext *context) {
            constexpr float hill = 42.0F;
            const auto from = Ray::argument<Vec3>(0);
            *static_cast<int32_t *>(context->args[1].p) = from.z > hill ? 1 : 0;
            *static_cast<Vec3 *>(context->args[2].p) = {.x = from.x, .y = from.y, .z = hill};
            context->result[0].i = 2;
        });
    openTeleport();
    CHECK(rows::choose("Forward & up"));
    CHECK(rows::choose("Teleport forward"));
    test::frames(60);
    CHECK_EQUAL(Place::count, 1);
    CHECK_EQUAL(placedAt().y, fake::playerPosition.y + 30.0F);
    CHECK_EQUAL(placedAt().z, 43.0F);
}

TEST(placesUsedLastStandAboveTheKinds) {
    const CatalogEntry &place = placeGroups[2][0].entries[0];
    start();
    openTeleport();
    CHECK(rows::choose("Places"));
    CHECK(test::shows(">1/9<"));
    CHECK(rows::choose("Fun & sport"));
    test::press(buttons::cross); /* the first group */
    test::press(buttons::cross); /* the first place */
    test::frames(200);
    const Vec3 first = placedAt();
    test::press(test::openCombo);
    const std::string saved = test::game.saved;

    start(saved.c_str());
    openTeleport();
    CHECK(rows::choose("Places"));
    CHECK(test::shows(">Last used<"));
    CHECK(rows::select(place.name));
    test::press(buttons::cross);
    test::frames(200);
    CHECK((placedAt() - first).length() < 0.2F);

    /* Triangle adds it from its own place, which stays when others are used. */
    test::press(buttons::triangle);
    test::frame();
    CHECK(rows::choose("Quick wheel"));
    test::press(buttons::cross);
    const RowPath path = wheelRows.on(0).at(0);
    CHECK_EQUAL(path.parent().parent(), RowPath("teleport/places/fun_sport"));
    test::press(test::openCombo);
    start();
    CHECK(useRowAt(path).result == UsedRow::Acted);
    test::frames(200);
    CHECK((placedAt() - first).length() < 0.2F);
}

/* Which row the position stands for, with the letter of its place, or -1. */
int32_t rowWithLetter(List<const CatalogEntry> entries) {
    for (int32_t i = 0; i < entries.size(); i++) {
        const std::string row = std::to_string(i + 1) + "/" + std::to_string(entries.size());
        if (test::shows((">" + std::string(1, entries[i].name[0]) + "   " + row + "<").c_str())) {
            return i;
        }
    }
    return -1;
}

TEST(showsTheLetterWhileGoingThroughPlaces) {
    const CatalogGroup *longest = &placeGroups[0][0];
    for (const CatalogGroup &group : placeGroups[0]) {
        longest = group.entries.size() > longest->entries.size() ? &group : longest;
    }
    start();
    openTeleport();
    CHECK(rows::choose("Places"));
    CHECK(rows::choose("Shops"));
    CHECK(rows::choose((std::string(longest->name) + " (" + std::to_string(longest->entries.size()) + ")").c_str()));
    test::frame(buttons::padDown);
    CHECK_EQUAL(rowWithLetter(longest->entries), -1);
    for (int32_t i = 0; i < 60; i++) {
        test::frame(buttons::padDown);
    }
    CHECK(rowWithLetter(longest->entries) > 0);
    test::frame();
    CHECK_EQUAL(rowWithLetter(longest->entries), -1);
}

TEST(savesPlaces) {
    start();
    openTeleport();
    CHECK(rows::choose("My places"));
    CHECK(test::shows(">1/1<")); /* empty slots have no row */
    CHECK(rows::choose("Save the place where I am now"));
    CHECK_EQUAL(test::game.message.substr(0, 7), "Saved: ");
    test::frame();
    CHECK(test::shows(">2/2<"));
    CHECK_EQUAL(Place::count, 0);
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("place0_x=0\n") == std::string::npos);

    start(saved.c_str());
    openTeleport();
    CHECK(rows::choose("My places"));
    test::press(buttons::cross); /* the first row */
    test::frames(200);
    CHECK(Freeze::count > 0);
    CHECK((placedAt() - fake::playerPosition).length() < 0.2F);
}

constexpr const char *twoPlaces = "place3_x=1000\nplace3_y=-2000\nplace3_z=300\nplace_name3=Pier\n"
                                  "saved_position_x=5000\nsaved_position_y=6000\nsaved_position_z=70\n";

TEST(goesToPlacesFromTheLastSession) {
    start(twoPlaces);
    openTeleport();
    CHECK(rows::choose("My places"));
    CHECK(test::shows(">Go there<"));
    CHECK(rows::choose("500, 600"));
    test::frames(200);
    CHECK_EQUAL(placedAt().x, 500.0F);
    CHECK(rows::choose("Pier"));
    test::frames(200);
    CHECK_EQUAL(placedAt().x, 100.0F);
    CHECK_EQUAL(placedAt().y, -200.0F);
}

TEST(namesAPlace) {
    start(twoPlaces);
    fake::Keyboard::use();
    openTeleport();
    CHECK(rows::choose("My places"));
    CHECK(rows::select("Pier"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK(test::shows(">Rename<"));
    test::press(buttons::cross);
    CHECK_EQUAL(fake::Keyboard::opened, 1);
    CHECK(fake::Keyboard::start == u"Pier");
    fake::Keyboard::confirm("  Beach house");
    CHECK(test::shows(">Beach house<"));
    CHECK(!test::shows(">Rename<")); /* Cross goes there again */
    CHECK_EQUAL(Freeze::count, 0);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("place_name3=Beach house\n") != std::string::npos);
}

TEST(replacesAndClearsAPlace) {
    start(twoPlaces);
    openTeleport();
    CHECK(rows::choose("My places"));
    CHECK(rows::select("Pier"));
    test::press(buttons::padRight);
    test::press(buttons::cross);
    CHECK(test::shows(">Replace what is saved here?<"));
    CHECK(test::shows(">Pier is gone for good. What you have now takes its place.<"));
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(test::game.message, "It is replaced.");
    test::press(buttons::cross);
    test::frames(200);
    CHECK((placedAt() - fake::playerPosition).length() < 0.2F);

    test::press(buttons::padLeft);
    test::press(buttons::cross);
    CHECK(test::shows(">Delete what is saved here?<"));
    CHECK(test::choose("No"));
    CHECK(test::shows(">Pier<"));
    test::press(buttons::cross);
    CHECK(test::choose("Yes"));
    test::frame();
    CHECK(!test::shows(">Pier<"));
    CHECK(test::shows(">1/2<"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("place3_x=0\n") != std::string::npos);
    CHECK(test::game.saved.find("place_name3=\n") != std::string::npos);
    CHECK(test::game.saved.find("saved_position_x=5000\n") != std::string::npos);
}

TEST(saysWhenAllPlacesAreTaken) {
    std::string settings = "saved_position_x=1\n";
    for (int32_t i = 0; i < 10; i++) {
        settings += "place" + std::to_string(i) + "_x=" + std::to_string(i + 1) + "\n";
    }
    start(settings.c_str());
    openTeleport();
    CHECK(rows::choose("My places"));
    CHECK(rows::choose("Save the place where I am now"));
    CHECK(test::game.message.find("no room") != std::string::npos);
}

TEST(aPlaceOnTheWheelIsUsedWhateverLeftAndRightChose) {
    start(twoPlaces);
    openTeleport();
    CHECK(rows::choose("My places"));
    CHECK(rows::select("Pier"));
    test::press(buttons::padLeft);
    CHECK(test::shows(">Delete<"));
    test::press(test::openCombo);
    const RowPath path("teleport/my_places/slot_4");
    CHECK(useRowAt(path).result == UsedRow::Acted);
    test::frames(200);
    CHECK_EQUAL(placedAt().x, 100.0F);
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
    CHECK(rows::choose("Base jumps"));
    CHECK(rows::choose("Buffalo (2007)"));
    test::frames(20);
    CHECK_EQUAL(static_cast<int32_t>(placedAt().x), -795);
    CHECK(rows::choose("Vice Civic Center")); /* without a text of the game */
}
