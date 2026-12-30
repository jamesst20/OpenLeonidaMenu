#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"
#include "rows.hpp"
#include "teleport/scenes.hpp"

#include "ol/ol.hpp"

#include <cstring>

/* Parts of the world that the game's own names describe. */

using namespace ol;

namespace {

using Place = test::Recorded<natives::entitySetPosition>;
using On = test::Recorded<menu::natives::mapOn>;
using Off = test::Recorded<menu::natives::mapOff>;

constexpr uint8_t shown = 0;
constexpr uint8_t notShown = 3;

/* One group of the game's table, with room for 16 parts. */
struct Table {
    struct Slot {
        uint64_t id;
        uint32_t count;
        uint32_t isKnown;
        uint64_t parts;
        uint8_t state;
    };

    uint8_t tags[16];
    Slot slots[16];
};

Table table;
const void *tablePointer = &table;
uint32_t groupCount = 1;

void putPart(int32_t slot, uint64_t id, uint8_t state) {
    table.tags[slot] = static_cast<uint8_t>(id & 0x7fU);
    table.slots[slot] = {.id = id, .count = 1, .isKnown = 1, .parts = 0, .state = state};
}

void start() {
    test::start();
    Place::use();
    On::use();
    Off::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 5.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    std::memset(static_cast<void *>(&table), 0, sizeof table);
    std::memset(table.tags, 0x80, sizeof table.tags);
    test::put(menu::addresses::mapStates, &tablePointer);
    test::put(menu::addresses::mapStateGroups, &groupCount);
    test::putRest(needs<menu::natives::mapRemove, Player::teleportNeeds>);
    test::openMenu();
    CHECK(rows::choose("Teleport"));
    CHECK(rows::choose("Hidden maps"));
}

} // namespace

TEST(showsASceneAndHidesItAgain) {
    start();
    const HiddenMap &party = worldScenes[0];
    putPart(0, party.id, notShown);
    CHECK(rows::choose("Parties & scenes"));
    CHECK(rows::choose(party.name));
    CHECK_EQUAL(On::count, 1);
    CHECK_EQUAL(On::args[0].u, party.id);
    table.slots[0].state = shown;
    test::frames(100);
    CHECK_EQUAL(Place::argument<Vec3>(2).x, party.floor.x);
    CHECK_EQUAL(Place::argument<Vec3>(2).z, 6.0F);

    test::press(buttons::circle);
    CHECK(rows::choose("Leave the hidden map"));
    CHECK_EQUAL(Off::count, 1);
    CHECK_EQUAL(Off::args[0].u, party.id);
    test::frames(100);
}

TEST(leavesASceneThatIsAlreadyThere) {
    start();
    const HiddenMap &party = worldScenes[0];
    putPart(0, party.id, shown);
    CHECK(rows::choose("Parties & scenes"));
    CHECK(rows::choose(party.name));
    test::frames(100);
    CHECK_EQUAL(On::count, 0);
    test::press(buttons::circle);
    CHECK(rows::choose("Leave the hidden map"));
    CHECK_EQUAL(Off::count, 0);
}

TEST(scenesHaveTheIdsOfTheGame) {
    CHECK_EQUAL(worldScenes[0].id, 0x471b4cfbf7d6a2faU);
    for (const HiddenMap &scene : worldScenes) {
        CHECK_EQUAL(scene.off, 0); /* nothing is taken away */
        CHECK(scene.floor.z <= HiddenMap::noHeight);
    }
}
