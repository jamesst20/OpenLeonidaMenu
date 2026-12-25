#include "check.hpp"
#include "fake_natives.hpp"
#include "fake_texts.hpp"
#include "game.hpp"

#include "ol/ol.hpp"
#include "teleport/teleport.hpp"

#include <cstring>

using namespace ol;

namespace {

constexpr int32_t mostFrames = 400;
constexpr int32_t kinds = 12;

struct Area {
    uint32_t name;
    uint8_t unknown1[0x14];
    uint8_t isHidden;
    uint8_t unknown2[0x7];
};

/* Where the player is, for the game. */
struct Slot {
    uint64_t unknown;
    uintptr_t owner;
    Area areas[kinds];
    uint8_t isOnWater;
};

Slot slots[2];

struct {
    const Slot *slots;
    uint32_t stride;
    uint32_t count;
} list;

const void *listPointer = &list;
int32_t lookups;

void start() {
    test::start("area_names=1");
    std::memset(static_cast<void *>(slots), 0, sizeof slots);
    slots[1].owner = Player::current().object() | 1U; /* the lowest bits are flags */
    list = {.slots = slots, .stride = sizeof(Slot), .count = 2};
    test::put(menu::addresses::personAreas, &listPointer);
    test::put(
        menu::addresses::personAreaPlace, +[](uint32_t /*entity*/, uint32_t *place) {
            lookups++;
            *place = 1;
            return true;
        });
    test::put(values::entityId, 0x9c);
    test::put(menu::values::areaNames, offsetof(Slot, areas));
    test::put(menu::values::areaOnWater, offsetof(Slot, isOnWater));
}

void frame() {
    constexpr uint64_t frameTime = 16'667; /* microseconds */
    test::game.clock += frameTime;
    test::frame();
}

bool isShownSoon(const char *text) {
    for (int32_t i = 0; i < mostFrames; i++) {
        frame();
        if (test::shows(text)) {
            return true;
        }
    }
    return false;
}

bool isGoneSoon(const char *text) {
    for (int32_t i = 0; i < mostFrames; i++) {
        frame();
        if (!test::shows(text)) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST(namesEachAreaOnceOnArrival) {
    start();
    test::FakeTexts texts;
    slots[1].areas[0].name = texts.add("The State");
    slots[1].areas[4].name = texts.add("The City");
    test::frame();
    CHECK(!test::shows("The City"));
    CHECK(isShownSoon("The City"));
    CHECK(!test::shows("The State"));
    CHECK(isGoneSoon("The City"));
    CHECK(!isShownSoon("The City"));

    slots[1].areas[5].name = texts.add("The Beach");
    CHECK(isShownSoon("The Beach"));
}

TEST(namesTheWaterOnlyOnTheWater) {
    start();
    test::FakeTexts texts;
    slots[1].areas[4].name = texts.add("The City");
    slots[1].areas[5].name = texts.add("The Secret");
    slots[1].areas[5].isHidden = 1;
    slots[1].areas[7].name = texts.add("The River");
    CHECK(isShownSoon("The City"));
    CHECK(!isShownSoon("The River"));
    slots[1].isOnWater = 1;
    CHECK(isShownSoon("The River"));
    CHECK(!test::shows("The Secret"));
}

TEST(namesNoAreaOfSomebodyElse) {
    start();
    test::FakeTexts texts;
    slots[1].areas[4].name = texts.add("The City");
    slots[1].owner = 0x1000;
    CHECK(!isShownSoon("The City"));
}

TEST(looksForTheNameOnlyNowAndThen) {
    start();
    test::FakeTexts texts;
    slots[1].areas[4].name = texts.add("The City");
    lookups = 0;
    test::frames(60);
    CHECK_EQUAL(lookups, 4);
}
