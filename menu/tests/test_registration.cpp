#include "check.hpp"
#include "fake_owned.hpp"
#include "fake_script_objects.hpp"
#include "rows.hpp"
#include "vehicle/registration.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

using namespace ol;

/* Letting the garage take special vehicles. */

namespace {

using Objects = fake::ScriptObjects;

constexpr const char *row = "Bypass vehicle registration restrictions";
constexpr uint32_t checkPlace = 0x600;
constexpr uint32_t specialPlace = 0x640;
constexpr uint32_t requestPlace = 0x800;

struct Part {
    uint32_t place;
    std::vector<uint8_t> inGame;
};

/* All that is changed, as the game has it. */
const Part parts[] = {
    {specialPlace, {0xf6, 0xc2, 0x98, 0x34, 0xcf, 0x32, 0xb0, 0x17, 0xe0, 0x5e, 0x67, 0x67, 0x85, 0x57, 0x14,
                    0x1f, 0xcd, 0xd5, 0x31, 0x13, 0xe8, 0x0b, 0xb5, 0x20, 0xa6, 0xea, 0x01, 0xd9, 0x85, 0x00,
                    0xd3, 0xce, 0x11, 0xc4, 0xf7, 0xf6, 0xc2, 0x98, 0x34, 0xcf, 0x32, 0xb0, 0x17, 0xe0, 0x5e,
                    0x67, 0x67, 0x85, 0x1f, 0xcd, 0xd5, 0xc1, 0x13, 0xe8, 0xee, 0xb5, 0x20}},
    {requestPlace,
     {0x19, 0xb7, 0x95, 0x71, 0xfd, 0x20, 0xa6, 0xef, 0x93, 0xbf, 0x19, 0xb7, 0x40, 0x0f, 0xad, 0xc4, 0xee, 0x37,
      0xaa, 0x22, 0x81, 0x3e, 0x5d, 0x4d, 0x3e, 0x5d, 0xa8, 0xdd, 0x0b, 0xb1, 0xb3, 0xe0, 0xb1, 0x4a, 0xe8, 0xc1}},
    {requestPlace + 0xa1, {0x15, 0x90, 0xe2, 0x0f, 0x3c, 0x2d}},
    {requestPlace + 0xcb, {0xb1, 0xb3, 0xe0, 0xe9, 0xb2, 0x45, 0xc1}},
    {requestPlace + 0xe1, {0x3d, 0x84, 0xa4}},
    {requestPlace + 0x136, {0x3d, 0x84, 0xa4}},
    {requestPlace + 0x199, {0x3d, 0x84, 0xa4}},
};

uint8_t *codeAt(uint32_t place) {
    return reinterpret_cast<uint8_t *>(vehicleCheckCode() - checkPlace + place);
}

bool isInGame(const Part &part) {
    return std::memcmp(codeAt(part.place), part.inGame.data(), part.inGame.size()) == 0;
}

bool isAllAsInGame() {
    return std::ranges::all_of(parts, isInGame);
}

bool isAllChanged() {
    return std::ranges::none_of(parts, isInGame);
}

/* Where a call in the script leads. */
uint32_t calledAt(uint32_t place) {
    constexpr uint32_t keys[] = {235, 216, 201};
    const uint8_t *const code = codeAt(place);
    uint32_t called = 0;
    for (uint32_t i = 0; i < 3; i++) {
        called |= ((((code[3 + i] ^ keys[i]) * 147U) + 19U) & 0xffU) << (8 * i);
    }
    return called;
}

void loadScripts() {
    Objects::use();
    Objects::Object &owner = Objects::add({.id = 0x86b3cc08ce435ca6, .methods = 7});
    const Objects::Object &rules = Objects::add({.id = 0xca4027c183251116, .methods = 9});
    owner.keep(0x18, rules);
    Objects::offer(0x0eb4a306, owner);
    Objects::method(rules, {.slot = 8, .code = menu::values::garageCheck, .starts = 0x5d3eb6a7137c96d6}, checkPlace,
                    [](const std::vector<uint64_t> & /*arguments*/) { return uint64_t{0}; });
    test::put(menu::values::garageCheckSpecial, specialPlace);
    test::put(menu::values::garageRequest, requestPlace);
    for (const Part &part : parts) {
        std::memcpy(codeAt(part.place), part.inGame.data(), part.inGame.size());
    }
}

void start() {
    test::start();
    FakeOwned::use();
    loadScripts();
    test::putRest(needs<registrationNeeds>);
    test::openMenu();
    CHECK(rows::choose("Vehicles"));
    CHECK(rows::choose("Garage"));
}

} // namespace

TEST(changesTheScriptOnlyWhileItIsOn) {
    start();
    test::frames(60);
    CHECK(isAllAsInGame());
    CHECK(rows::choose(row));
    test::frames(60);
    CHECK(isAllChanged());
    CHECK(rows::choose(row));
    test::frames(60);
    CHECK(isAllAsInGame());
}

TEST(callsTheFunctionsThatItAdded) {
    start();
    CHECK(rows::choose(row));
    test::frames(60);
    constexpr uint8_t function[] = {0x37, 0xab, 0x15};
    for (const uint32_t call : {requestPlace + 21, requestPlace + 0xcb}) {
        const uint32_t called = calledAt(call);
        CHECK(called > specialPlace && called < specialPlace + parts[0].inGame.size());
        CHECK(std::memcmp(codeAt(called), function, sizeof function) == 0);
    }
}

TEST(changesItAgainAfterALoad) {
    start();
    CHECK(rows::choose(row));
    test::frames(60);
    loadScripts();
    CHECK(isAllAsInGame());
    test::frames(60);
    CHECK(isAllChanged());
}

TEST(putsBackWhatAnotherMenuChanged) {
    start();
    CHECK(rows::choose(row));
    test::frames(60);
    registersAnyVehicle = false;
    test::frames(60);
    CHECK(isAllAsInGame());
}

TEST(leavesAnUnknownScriptAlone) {
    for (const Part &part : parts) {
        start();
        codeAt(part.place)[1] ^= 1U;
        const std::vector<uint8_t> before(codeAt(0), codeAt(0x1000));
        CHECK(rows::choose(row));
        test::frames(60);
        CHECK(std::memcmp(codeAt(0), before.data(), before.size()) == 0);
        CHECK(test::game.message.find("not as expected") != std::string::npos);
    }
}
