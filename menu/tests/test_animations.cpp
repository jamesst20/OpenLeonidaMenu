#include "check.hpp"
#include "fake_natives.hpp"
#include "recorded.hpp"

#include "animations/favourites.hpp"
#include "animations/tennis.hpp"
#include "ol/ol.hpp"

#include <bit>
#include <cstring>
#include <string>

/* Clips: favourites, what is playing, and the tennis swing. */

using namespace ol;

namespace {

using Load = test::Recorded<menu::natives::animationLoad>;
using Loaded = test::Recorded<menu::natives::animationLoaded>;
using Progress = test::Recorded<menu::natives::animationProgress>;
using Health = test::Recorded<natives::entityHealth>;
using Vehicle = test::Recorded<natives::pedVehicle>;

constexpr size_t originField = 0xe8;
constexpr uint32_t barFile = 0x4820dc7e;
constexpr uint32_t usualClip = 0x44e21c90;

Clip played;
int32_t plays;

void animate(NativeContext *context) {
    const auto *animation = static_cast<const uint8_t *>(context->args[2].p);
    std::memcpy(&played.file, animation + 0x8, sizeof played.file);
    std::memcpy(&played.name, animation + 0xc, sizeof played.name);
    plays++;
}

void openAnimations(const char *settings = nullptr) {
    test::start(settings);
    Load::use();
    Loaded::use();
    Loaded::result = 1;
    Progress::use();
    Health::use();
    Health::result = 100;
    Vehicle::use();
    test::put(menu::natives::pedAnimate, animate);
    test::put(values::entityOrigin, originField);
    std::memset(fake::playerObject + originField, 0xff, sizeof(uint32_t));
    played = {};
    plays = 0;
    test::openMenu();
    CHECK(test::choose("Animations Menu"));
}

void playBarRock() {
    CHECK(test::choose("Clips"));
    CHECK(test::choose("Club (17)"));
    CHECK(test::choose("Bar rock (male)"));
    test::frame();
    test::press(buttons::circle);
}

/* As the native answers. */
void setProgress(float progress) {
    Progress::result = std::bit_cast<uint32_t>(progress);
}

} // namespace

TEST(keepsFavouriteClips) {
    openAnimations();
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(test::choose("Add or remove the last clip as favourite"));
    CHECK_EQUAL(test::game.help, "Play a clip first.");
    playBarRock();
    CHECK_EQUAL(played.file, barFile);
    CHECK(test::choose("Add or remove the last clip as favourite"));
    test::press(test::openCombo);

    const std::string saved = test::game.saved;
    openAnimations(saved.c_str());
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(test::choose("Favourite clips"));
    CHECK(test::choose("Bar rock (male)"));
    test::frame();
    CHECK_EQUAL(plays, 1);
    CHECK_EQUAL(played.file, barFile);
    CHECK_EQUAL(played.name, usualClip);

    test::press(buttons::circle);
    CHECK(test::choose("Add or remove the last clip as favourite"));
    CHECK_EQUAL(favouriteClips::size(), 0);
}

TEST(tellsWhatIsPlaying) {
    openAnimations();
    test::putRest(needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>);
    CHECK(test::shows("Nothing"));
    playBarRock();
    test::press(buttons::circle);
    setProgress(0.42F);
    test::frames(2);
    CHECK_EQUAL(Progress::args[2].u, barFile);
    CHECK_EQUAL(Progress::args[3].u, usualClip);
    CHECK(test::shows("Bar rock (male), 42 %"));
    setProgress(0.0F);
    test::frames(3); /* between two rounds */
    CHECK(test::shows("Bar rock (male), 42 %"));
    test::frames(20);
    CHECK(test::shows("Nothing"));
}

/* --- Tennis ---------------------------------------------------------------------------------- */

namespace {

constexpr uint32_t swingFile = 0xa9e09b7a;
constexpr uint32_t firstClip = 0x1234;

/* The store of animation files, with one file after another that has the same remainder. */
struct FakeStore {
    struct File {
        uint32_t name;
        uint32_t slot;
        uint32_t next;
    };
    struct Node {
        uint32_t name;
        uint8_t unknown[0xc];
        const Node *next;
    };

    static inline Node usual = {.name = usualClip, .next = nullptr};
    static inline Node first = {.name = firstClip, .next = &usual};
    static inline const Node *clips[2] = {nullptr, &first};
    alignas(8) static inline uint8_t file[0x58];
    alignas(8) static inline uint8_t pool[3][16];
    static inline File files[2] = {{.name = 7, .slot = 0, .next = 1}, {.name = swingFile, .slot = 2, .next = ~0U}};
    static inline uint32_t buckets[1] = {0};
    alignas(8) static inline uint8_t store[0x60];

    template <typename T> static void set(uint8_t *place, const T &value) { std::memcpy(place, &value, sizeof value); }

    static void use(bool hasUsual) {
        first.next = hasUsual ? &usual : nullptr;
        set(file + 0x48, static_cast<const void *>(clips));
        set(file + 0x50, uint32_t{0x20002});
        set(pool[2], static_cast<const void *>(file));
        set(store, static_cast<const void *>(pool));
        set(store + 0x8, uint32_t{16});
        set(store + 0xc, uint32_t{3});
        set(store + 0x40, static_cast<const void *>(files));
        set(store + 0x50, static_cast<const void *>(buckets));
        set(store + 0x58, uint32_t{1});
        test::put(menu::addresses::animationFiles, store);
    }
};

using HasWeapon = test::Recorded<natives::pedHasWeapon>;
using Equip = test::Recorded<natives::pedEquipWeapon>;

Weapon held;

void openTennis(bool hasUsualClip) {
    openAnimations();
    FakeStore::use(hasUsualClip);
    HasWeapon::use();
    held = Weapon::None;
    test::put(
        natives::pedCurrentWeapon,
        +[](NativeContext *context) { std::memcpy(context->args[2].p, &held, sizeof held); });
    Equip::use();
    test::putRest(tennisNeeds);
    test::frame();
}

} // namespace

TEST(swingsAnEmptyHand) {
    openTennis(true);
    CHECK(test::choose("Tennis swing"));
    test::frames(2);
    CHECK_EQUAL(plays, 1);
    CHECK_EQUAL(played.file, swingFile);
    CHECK_EQUAL(played.name, usualClip);
    CHECK_EQUAL(Equip::count, 0);
    CHECK(test::game.help.find("Tennis Racket") != std::string::npos);
    test::frames(10);
    CHECK_EQUAL(plays, 1);
}

TEST(takesTheRacketBeforeTheSwing) {
    openTennis(false);
    HasWeapon::result = 1;
    CHECK(test::choose("Tennis swing"));
    test::frames(20);
    CHECK(Load::count >= 19); /* so that the game keeps the file until then */
    CHECK_EQUAL(Equip::count, 1);
    CHECK_EQUAL(plays, 0);
    held = Weapon::TennisRacket;
    test::frame();
    CHECK_EQUAL(plays, 1);
    CHECK_EQUAL(played.name, firstClip);
}
