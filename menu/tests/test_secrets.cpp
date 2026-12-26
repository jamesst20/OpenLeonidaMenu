#include "check.hpp"
#include "common/door_abi.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

using namespace ol;

namespace {

/* --- Doors ----------------------------------------------------------------------------------- */

using Objects = test::FakeEntities<3>; /* the last one is no door */

struct Door {
    bool isLocked = true; /* when no script says anything else */
    uint32_t decides = 0;
    uint32_t answers = 0;

    [[nodiscard]] bool locked() const { return (decides & 1U) != 0 ? (answers & 1U) != 0 : isLocked; }
};

constexpr uint64_t firstDoor = 0x5000;
constexpr size_t nameField = 0xa8;
Door doors[2];

Door *doorOf(uint64_t id) {
    return id >= firstDoor && id < firstDoor + std::size(doors) ? &doors[id - firstDoor] : nullptr;
}

using MapName = menu::abi::MapName;

MapName mapNameOf(uintptr_t object) {
    MapName name = {};
    std::memcpy(&name, reinterpret_cast<const void *>(object + nameField), sizeof name);
    return name;
}

uint64_t doorNumberOf(const MapName *name) {
    return name->halves[0];
}

void setLocked(NativeContext *context) {
    Door &door = *doorOf(context->args[0].u);
    CHECK_EQUAL(context->args[1].u, 1);
    if (context->args[4].u != 0) {
        door.decides = 0;
        door.answers = 0;
    } else {
        door.decides = static_cast<uint32_t>(context->args[2].u);
        door.answers = static_cast<uint32_t>(context->args[3].u);
    }
}

void openLocks() {
    test::openMenu();
    CHECK(test::choose("Misc Menu"));
    CHECK(test::choose("Doors, safes and map"));
}

void startWithDoors() {
    test::start("");
    Objects::use(EntityKind::Object);
    std::ranges::fill(doors, Door{});
    for (int32_t slot = 0; slot < 3; slot++) {
        Objects::set(slot, 0x70, fake::playerPosition);
    }
    Objects::set(0, nameField, firstDoor);
    Objects::set(1, nameField, firstDoor + 1);
    test::put(values::entityPlace, 0x70);
    test::put(values::entityCell, 0x90);
    test::put(menu::values::doorWish, offsetof(Door, decides));
    test::put(menu::addresses::doorFind, +[](uint64_t id) { return reinterpret_cast<uintptr_t>(doorOf(id)); });
    test::put(menu::addresses::objectMapName, mapNameOf);
    test::put(menu::addresses::doorNumber, doorNumberOf);
    test::put(
        menu::natives::doorLocked,
        +[](NativeContext *context) { context->result[0].u = doorOf(context->args[0].u)->locked() ? 1 : 0; });
    test::put(menu::natives::doorSetLocked, setLocked);
    openLocks();
}

/* --- Safes ----------------------------------------------------------------------------------- */

struct Code {
    uint32_t name;
    uint8_t unknown[0x84];
};

struct Group {
    uint8_t used[16];
    Code codes[16];
};

struct Table {
    uint32_t groups;
    const Group *first;
};

Group groups[2];
const Table table = {.groups = 2, .first = groups};
std::vector<uint32_t> learned;

void startWithSafes() {
    test::start("");
    learned.clear();
    std::memset(groups, 0, sizeof groups);
    for (Group &group : groups) {
        std::ranges::fill(group.used, 0x80);
    }
    test::put(menu::addresses::safeCodes, &table);
    test::put(
        menu::natives::safeCodeKnown, +[](NativeContext *context) {
            context->result[0].u = std::ranges::find(learned, context->args[0].u) != learned.end() ? 1 : 0;
        });
    test::put(
        menu::natives::safeCodeLearn,
        +[](NativeContext *context) { learned.push_back(static_cast<uint32_t>(context->args[0].u)); });
    openLocks();
}

void putCode(int32_t group, int32_t place, uint32_t name) {
    groups[group].used[place] = name & 0x7fU;
    groups[group].codes[place].name = name;
}

} // namespace

TEST(opensLockedDoorsAndLocksThemAgain) {
    startWithDoors();
    CHECK(test::choose("Master key"));
    test::frames(30);
    CHECK(!doors[0].locked());
    CHECK(!doors[1].locked());
    CHECK(test::choose("Master key"));
    test::frame();
    CHECK(doors[0].locked());
    CHECK_EQUAL(doors[0].decides, 0);
}

TEST(givesAMissionItsLockBack) {
    startWithDoors();
    doors[0] = {.isLocked = false, .decides = 1, .answers = 1};
    doors[1] = {.isLocked = false};
    CHECK(test::choose("Master key"));
    test::frames(30);
    CHECK(!doors[0].locked());
    CHECK_EQUAL(doors[1].decides, 0);
    CHECK(test::choose("Master key"));
    test::frame();
    CHECK_EQUAL(doors[0].decides, 1);
    CHECK_EQUAL(doors[0].answers, 1);
}

TEST(learnsAllSafeCodesAfterAskingOnce) {
    startWithSafes();
    putCode(0, 3, 0x111);
    putCode(1, 15, 0x222);
    learned.push_back(0x111);
    CHECK(test::choose("Learn all safe codes (for good)"));
    test::frames(20);
    CHECK_EQUAL(learned.size(), 1U);
    CHECK(test::choose("Learn all safe codes (for good)"));
    test::frames(20);
    CHECK_EQUAL(learned.size(), 2U);
    CHECK_EQUAL(learned.back(), 0x222U);
}

TEST(revealsTheMapAfterAskingOnce) {
    using Reveal = test::Recorded<menu::natives::mapReveal>;
    test::start("");
    Reveal::use();
    openLocks();
    CHECK(test::choose("Reveal the whole map (for good)"));
    test::frames(5);
    CHECK_EQUAL(Reveal::count, 0);
    CHECK(test::choose("Reveal the whole map (for good)"));
    test::frames(260);
    CHECK_EQUAL(Reveal::count, 261 * 381);
}

/* --- More moves and the body ------------------------------------------------------------------- */

namespace {

struct Meters {
    alignas(8) uint8_t data[0x90];
    alignas(8) uint8_t meters[2][0x80];
} person;

template <typename T> void write(uint8_t *place, T value) {
    std::memcpy(place, &value, sizeof value);
}

} // namespace

TEST(focusFillsOnlyItsOwnMeter) {
    using Fill = test::Recorded<menu::natives::pedSetFocus>;
    test::start("player_focus=1\n");
    person = {};
    test::put(values::entityId, 0x9c);
    write(person.data + 0x70, reinterpret_cast<uintptr_t>(person.meters[0]));
    write(person.data + 0x78, reinterpret_cast<uintptr_t>(person.meters[1]));
    write<uint32_t>(person.meters[0] + 0x78, 9);
    write<uint32_t>(person.meters[1] + 0x78, 2);
    for (auto &meter : person.meters) {
        write(meter + 0x50, 50.0F);
        write(meter + 0x54, 100.0F);
    }
    test::put(menu::addresses::pedMeters, +[](uint32_t) { return reinterpret_cast<uintptr_t>(person.data); });
    using Health = test::Recorded<natives::entityHealth>;
    Health::use();
    Health::result = 200;
    Fill::use();
    test::frames(12);
    CHECK(Fill::count > 0);
    CHECK_EQUAL(Fill::args[2].i, 1);
    CHECK_EQUAL(Fill::argument<float>(3), 0.5F);
}

TEST(slowMotionEnds) {
    using Speed = test::Recorded<menu::natives::timeScale>;
    test::start("");
    Speed::use();
    test::frames(40);
    CHECK_EQUAL(Speed::count, 0);
    test::openMenu();
    CHECK(test::choose("Player"));
    CHECK(test::choose("More moves"));
    CHECK(test::select("Slow motion"));
    test::press(buttons::padRight);
    test::frames(2);
    CHECK_EQUAL(Speed::argument<float>(0), 0.75F);
    test::press(buttons::circle);
    test::press(buttons::circle);
    CHECK(test::choose("Turn everything off"));
    test::frames(2);
    CHECK_EQUAL(Speed::argument<float>(0), 1.0F);
    const int32_t calls = Speed::count;
    test::frames(100);
    CHECK_EQUAL(Speed::count, calls);
}
