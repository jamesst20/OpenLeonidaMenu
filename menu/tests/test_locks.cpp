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
    CHECK(test::choose("World Menu"));
    CHECK(test::choose("Doors & safes"));
}

void startWithDoors() {
    test::start();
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
    test::start();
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
    CHECK(test::choose("Master key (opens locked doors)"));
    test::frames(30);
    CHECK(!doors[0].locked());
    CHECK(!doors[1].locked());
    CHECK(test::choose("Master key (opens locked doors)"));
    test::frame();
    CHECK(doors[0].locked());
    CHECK_EQUAL(doors[0].decides, 0);
}

TEST(givesAMissionItsLockBack) {
    startWithDoors();
    doors[0] = {.isLocked = false, .decides = 1, .answers = 1};
    doors[1] = {.isLocked = false};
    CHECK(test::choose("Master key (opens locked doors)"));
    test::frames(30);
    CHECK(!doors[0].locked());
    CHECK_EQUAL(doors[1].decides, 0);
    CHECK(test::choose("Master key (opens locked doors)"));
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
