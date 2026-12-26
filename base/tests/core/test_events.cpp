#include <utility>

#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"
#include "recorded.hpp"
#include <utility>

using namespace ol;

namespace {

using PedVehicle = test::Recorded<natives::pedVehicle>;
using Health = test::Recorded<natives::entityHealth>;
using WantedLevel = test::Recorded<natives::wantedLevel>;

std::string heard;
uint32_t held; /* the weapon */

void hear(const std::string &what) {
    heard += what + " ";
}

/* What was heard since the last time. */
std::string news() {
    return std::exchange(heard, "");
}

constexpr Events everything = {
    .playStarted = [] { hear("play"); },
    .playEnded = [] { hear("end"); },
    .playerDied = [] { hear("died"); },
    .playerRevived = [] { hear("revived"); },
    .vehicleEntered = [](const Vehicle &vehicle) { hear("in" + std::to_string(vehicle.handle().lo)); },
    .vehicleLeft = [](const Vehicle &vehicle) { hear("out" + std::to_string(vehicle.handle().lo)); },
    .weaponChanged =
        [](Weapon weapon, Weapon before) {
            hear("weapon" + std::to_string(static_cast<uint32_t>(before)) + ">" +
                 std::to_string(static_cast<uint32_t>(weapon)));
        },
    .wantedLevelChanged = [](int32_t stars,
                             int32_t before) { hear("stars" + std::to_string(before) + ">" + std::to_string(stars)); },
    .menuOpened = [] { hear("open"); },
    .menuClosed = [] { hear("closed"); },
};

void currentWeapon(NativeContext *context) {
    *static_cast<uint32_t *>(context->args[2].p) = held;
}

/* On foot, alive and with empty hands. */
void start() {
    test::start();
    PedVehicle::use();
    Health::use();
    WantedLevel::use();
    Health::result = 100;
    held = 0;
    test::put(natives::pedCurrentWeapon, currentWeapon);
    test::events = everything;
    heard.clear();
}

void stop() {
    test::events = {};
}

void load() {
    test::game.loading = 1;
    test::frame();
}

void finishLoading() {
    test::game.loading = 0;
    while (!isInPlay()) {
        test::frame();
    }
}

} // namespace

TEST(tellsWhenPlayStartsAndEnds) {
    start();
    test::frames(3);
    CHECK_EQUAL(news(), "play ");
    load();
    test::frames(3);
    CHECK_EQUAL(news(), "end ");
    finishLoading();
    CHECK_EQUAL(news(), "play ");
    stop();
}

TEST(tellsAboutVehicles) {
    start();
    test::frame();
    news();
    PedVehicle::result = 5;
    test::frames(3);
    CHECK_EQUAL(news(), "in5 ");
    PedVehicle::result = 6;
    test::frame();
    CHECK_EQUAL(news(), "out5 in6 ");
    PedVehicle::result = 0;
    test::frame();
    CHECK_EQUAL(news(), "out6 ");
    stop();
}

TEST(tellsWhatThePlayerHasWhenPlayStarts) {
    start();
    PedVehicle::result = 5;
    WantedLevel::result = 2;
    held = 9;
    test::frames(2);
    CHECK_EQUAL(news(), "play in5 weapon0>9 stars0>2 ");
    load();
    CHECK_EQUAL(news(), "out5 weapon9>0 stars2>0 end ");
    finishLoading();
    CHECK_EQUAL(news(), "play in5 weapon0>9 stars0>2 ");
    stop();
}

TEST(tellsAboutWeaponsAndStars) {
    start();
    test::frame();
    news();
    held = 9;
    test::frames(2);
    held = 8;
    test::frames(2);
    CHECK_EQUAL(news(), "weapon0>9 weapon9>8 ");
    WantedLevel::result = 3;
    test::frames(2);
    WantedLevel::result = 0;
    test::frames(2);
    CHECK_EQUAL(news(), "stars0>3 stars3>0 ");
    stop();
}

TEST(tellsAboutADeath) {
    start();
    test::frame();
    news();
    Health::result = 0;
    test::frames(3);
    CHECK_EQUAL(news(), "died ");
    Health::result = 100;
    test::frames(3);
    CHECK_EQUAL(news(), "revived ");
    stop();
}

TEST(comesBackAfterALoadingScreen) {
    start();
    test::frame();
    Health::result = 0;
    test::frame();
    news();
    load();
    Health::result = 100;
    finishLoading();
    CHECK_EQUAL(news(), "end play revived ");
    stop();
}

TEST(tellsAboutTheMenu) {
    start();
    test::frame();
    news();
    test::press(test::openCombo);
    test::frame();
    CHECK_EQUAL(news(), "open ");
    test::press(test::openCombo);
    test::frame();
    CHECK_EQUAL(news(), "closed ");
    stop();
}

TEST(looksUpOnlyWhatIsAwaited) {
    start();
    test::events = {.playStarted = [] { hear("play"); }};
    test::frames(3);
    CHECK_EQUAL(news(), "play ");
    CHECK_EQUAL(PedVehicle::count, 0);
    CHECK_EQUAL(Health::count, 0);
    CHECK_EQUAL(WantedLevel::count, 0);
    stop();
}

TEST(aTaskFromAnEventStartsToWaitInTheNextFrame) {
    start();
    test::events.vehicleEntered = [](const Vehicle & /*vehicle*/) {
        Scheduler::later({.frames = 1}, [] { hear("next"); });
        Scheduler::later({.seconds = 0.2F}, [] { hear("later"); });
    };
    test::frame();
    news();
    PedVehicle::result = 5;
    constexpr uint64_t gap = 100'000; /* microseconds */
    const char *const expected[] = {"", "next ", "later ", ""};
    for (const char *const now : expected) {
        test::game.clock += gap;
        test::frame();
        CHECK_EQUAL(news(), now);
    }
    stop();
}
