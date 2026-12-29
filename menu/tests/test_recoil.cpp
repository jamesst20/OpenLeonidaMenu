#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

#include <cstddef>
#include <cstdint>

using namespace ol;

namespace {

using Shooting = test::Recorded<menu::natives::pedShooting>;

struct Shake {
    uint8_t unknown[0x30];
    uint16_t frames;
    uint16_t room;
};

struct Entry {
    uint32_t name;
    const Shake *shake;
    const Entry *next;
};

struct File {
    uint8_t unknown[0x18];
    const Entry *const *buckets;
    uint32_t bucketCount;
};

struct Files {
    uint32_t unknown;
    uint32_t count;
    const File *const *files;
};

constexpr uint32_t swayName = 0xd4c691cb;

Shake pistol;
Shake sway;
Shake other;
uint8_t kick;

/* All in one bucket. */
const Entry last = {.name = swayName, .shake = &sway, .next = nullptr};
const Entry middle = {.name = textKeyOf("PISTOL_RECOIL_SHAKE"), .shake = &pistol, .next = &last};
const Entry first = {.name = 1, .shake = &other, .next = &middle};
const Entry *const buckets[] = {&first};
const File file = {.unknown = {}, .buckets = buckets, .bucketCount = 1};
const File empty = {};
const File *const fileList[] = {&empty, nullptr, &file};
const Files files = {.unknown = 0, .count = 3, .files = fileList};
const Files *const table = &files;

void openAimbot() {
    test::start();
    Shooting::use();
    kick = 1;
    for (Shake *shake : {&pistol, &sway, &other}) {
        *shake = {.unknown = {}, .frames = 4, .room = 4};
    }
    test::put(menu::addresses::recoilOn, &kick);
    test::put(menu::addresses::cameraShakes, &table);
    test::openMenu();
    CHECK(rows::choose("Weapons"));
    CHECK(rows::choose("Aimbot"));
}

} // namespace

TEST(mutesTheShakesOfShotsAndGivesThemBack) {
    openAimbot();
    CHECK(rows::choose("No recoil"));
    CHECK_EQUAL(pistol.frames, 0);
    CHECK_EQUAL(sway.frames, 4);
    CHECK_EQUAL(other.frames, 4);

    pistol.frames = 4; /* the game loaded them again */
    test::frames(30);
    CHECK_EQUAL(pistol.frames, 0);

    CHECK(rows::choose("No recoil"));
    CHECK_EQUAL(pistol.frames, 4);
}

TEST(stopsTheKickOnlyAfterTheLastShot) {
    openAimbot();
    CHECK(rows::choose("No recoil"));
    Shooting::result = 1;
    test::frames(100);
    CHECK_EQUAL(kick, 1);

    Shooting::result = 0;
    test::frames(100);
    CHECK_EQUAL(kick, 0);

    CHECK(rows::choose("No recoil"));
    CHECK_EQUAL(kick, 1);
}

TEST(mutesTheSwayAlone) {
    openAimbot();
    CHECK(rows::choose("No sway"));
    CHECK_EQUAL(sway.frames, 0);
    CHECK_EQUAL(pistol.frames, 4);
    CHECK_EQUAL(kick, 1);

    CHECK(rows::choose("No sway"));
    CHECK_EQUAL(sway.frames, 4);
}
