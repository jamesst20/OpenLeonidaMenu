#include "check.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "common/tasks.hpp"
#include "vehicle/gadgets.hpp"
#include "vehicle/gearbox.hpp"

#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>
#include <string>

/* The gears that the player changes. */

using namespace ol;

namespace {

using Cars = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using Health = test::Recorded<natives::entityHealth>;
using Seat = test::Recorded<menu::natives::pedSeat>;

constexpr uint32_t both = buttons::padLeft | buttons::padRight;
constexpr uint32_t shoulders = buttons::l1 | buttons::r1;
const std::string withShoulders = "manual_gears=1\nmanual_gears_buttons=1\n";
constexpr size_t idField = 0x9c;

float metres; /* per second */

bool isPhoneOpen;
uintptr_t taskLists[0x670 / sizeof(uintptr_t)];
constexpr uintptr_t phoneList = 0x658;
const auto phoneTasks = reinterpret_cast<uintptr_t>(taskLists); /* any place that can be read */

struct Engine {
    uint8_t unknown1[0x34];
    float revs; /* these are in radians per second */
    uint8_t unknown2[0x38];
    float most;
    float idle;
};
struct Data {
    uint8_t unknown[0xec];
    uint32_t engines;
    uint8_t firstEngine[8];
};
Engine engine;
Data data;

int gearsKind;
constexpr float ratios[] = {-4.0F, 4.0F, 2.5F, 1.8F, 1.4F, 1.15F, 1.0F};
struct Gears {
    const void *kind;
    uint8_t unknown1[0xad];
    uint8_t isElectric;
    uint8_t unknown2[2];
    const float *ratios;
};
static_assert(offsetof(Gears, isElectric) == 0xb5 && offsetof(Gears, ratios) == 0xb8);
Gears gears;

constexpr uint32_t room = 4;
GearboxData gearboxes[room];
struct List {
    GearboxData *first;
    uint32_t size;
    uint32_t room;
    uint32_t used;
};
List list;
const List *listPlace = &list;

GearboxData &box(int32_t car = 0) {
    return gearboxes[car + 1];
}

void addGearbox(int32_t car) {
    box(car) = {};
    box(car).owner = Cars::object(car) | 1U; /* with a flag of the game */
    box(car).handling = reinterpret_cast<uintptr_t>(&gears);
    box(car).gears = 7;
    box(car).firstForwards = 1;
    box(car).highest = 6;
    box(car).gear = 1;
    box(car).wanted = 1;
    box(car).ratio = 10.0F;
    box(car).clutch = 1.0F;
}

bool isFree(int32_t car) {
    return box(car).highest == 6 && box(car).lowest == 0;
}

void sitIn(int32_t car) {
    PedVehicle::result = Cars::handle(car).lo;
}

/* What the game does after a frame of the menu: it wants a gear, keeps that between its limits, and changes to it. */
int32_t automatic; /* that it would take by itself */
uint32_t drive(uint32_t buttons = 0) {
    const uint32_t hidden = test::frame(buttons);
    box().wanted = std::max(std::min(automatic, box().highest), box().lowest);
    box().gear = box().wanted;
    box().ratio = box().gear == 0 ? -10.0F : 10.0F;
    return hidden;
}

void driveFor(int32_t frames) {
    for (int32_t i = 0; i < frames; i++) {
        drive();
    }
}

void tap(uint32_t button, uint32_t also = 0) {
    drive(also | button);
    drive(also | button);
    drive(also);
    drive(also);
}

/* Far enough for the game to drive there. */
void setWaypoint() {
    static Vec3 waypoint[0x20];
    static const void *const pointer = waypoint;
    std::ranges::fill(waypoint, Vec3{.x = 5000.0F, .y = 5000.0F});
    test::put(menu::addresses::waypoint, &pointer);
    test::put(menu::values::waypointPosition, 2 * sizeof(Vec3));
    test::put(menu::values::waypointHidden, sizeof(Vec3) + offsetof(Vec3, z)); /* which is 0 */
    test::putRest(needs<menu::natives::pedDriveTo, natives::pedStopTasks>);
}

void start(const std::string &settings = "manual_gears=1\n") {
    test::start(settings.c_str());
    gadgets::autoDrive = false;
    Cars::use(EntityKind::Vehicle);
    Cars::set(0, idField, 1U);
    Cars::set(1, idField, 2U);
    PedVehicle::use();
    Health::use();
    Health::result = 200;
    Seat::use();
    Seat::result = static_cast<uint32_t>(seats::driver);
    const Engine *const first = &engine;
    engine = {.unknown1 = {}, .revs = 300.0F, .unknown2 = {}, .most = 700.0F, .idle = 80.0F};
    data = {.unknown = {}, .engines = 1, .firstEngine = {}};
    std::memcpy(data.firstEngine, &first, sizeof first);
    gears = {.kind = &gearsKind, .unknown1 = {}, .isElectric = 0, .unknown2 = {}, .ratios = ratios};
    std::ranges::fill(gearboxes, GearboxData{});
    addGearbox(0);
    addGearbox(1);
    list = {.first = gearboxes, .size = sizeof(GearboxData), .room = room, .used = 2};
    test::put(values::entityId, idField);
    test::put(menu::values::vehicleEngines, offsetof(Data, engines));
    test::put(menu::addresses::vehicleSeal, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&data); });
    test::put(menu::addresses::gearboxList, static_cast<const void *>(&listPlace));
    test::put(menu::addresses::handlingGears, &gearsKind);
    test::put(
        natives::entityVelocity, +[](NativeContext *context) {
            const Vec3 velocity = {.x = metres};
            std::memcpy(context->result, &velocity, sizeof velocity);
        });
    isPhoneOpen = false;
    taskLists[phoneList / sizeof(uintptr_t)] = phoneTasks;
    test::put(
        menu::addresses::personTasks, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(taskLists); });
    test::put(
        menu::addresses::taskFind, +[](uintptr_t first, uintptr_t /*second*/, TaskKind kind, bool /*inBoth*/) {
            return static_cast<uintptr_t>(isPhoneOpen && first == phoneTasks && kind == TaskKind::Phone ? 1 : 0);
        });
    test::putRest(needs<Entity::velocityNeeds>);
    automatic = 1;
    metres = 20.0F;
    sitIn(0);
    driveFor(3);
}

} // namespace

TEST(thePlayerChangesTheGears) {
    start();
    CHECK_EQUAL(box().gear, 1);
    automatic = 5; /* the game would go up */
    drive();
    CHECK_EQUAL(box().gear, 1);
    tap(buttons::padRight);
    CHECK_EQUAL(box().gear, 2);
    tap(buttons::padRight, buttons::r2);
    CHECK_EQUAL(box().gear, 3);
    automatic = 1; /* and now down */
    driveFor(5);
    CHECK_EQUAL(box().gear, 3);
    tap(buttons::padLeft, buttons::r2);
    CHECK_EQUAL(box().gear, 2);
    for (int32_t i = 0; i < 9; i++) {
        tap(buttons::padRight);
    }
    CHECK_EQUAL(box().gear, 6); /* there is no more */
    engine.revs = 100.0F;
    for (int32_t i = 0; i < 9; i++) {
        tap(buttons::padLeft);
    }
    CHECK_EQUAL(box().gear, 1); /* never backwards by a tap */
}

TEST(manualGearsAreASwitch) {
    start("");
    CHECK(isFree(0));
    test::openMenu();
    CHECK(rows::choose("Manual gears"));
    drive();
    CHECK(!isFree(0));
    CHECK(rows::choose("Manual gears"));
    drive();
    CHECK(isFree(0));
}

/* Only the taps are taken from the game. */
TEST(theGameSeesALongPressButNoTap) {
    start();
    CHECK((drive(buttons::padLeft) & buttons::padLeft) != 0); /* from its first frame on */
    drive();
    tap(buttons::padRight);
    CHECK_EQUAL(box().gear, 2);
    uint32_t hidden = both;
    for (int32_t i = 0; i < 40; i++) {
        hidden = drive(buttons::padLeft);
    }
    CHECK_EQUAL(hidden & buttons::padLeft, 0U);
    driveFor(2);
    CHECK_EQUAL(box().gear, 2);
}

TEST(l1AndR1CanChangeTheGearsInstead) {
    start(withShoulders);
    CHECK((drive(buttons::r1) & buttons::r1) != 0); /* from its first frame on */
    driveFor(2);
    CHECK_EQUAL(box().gear, 2);
    tap(buttons::r1, buttons::r2);
    CHECK_EQUAL(box().gear, 3);
    tap(buttons::l1);
    CHECK_EQUAL(box().gear, 2);
    CHECK_EQUAL(drive(buttons::padRight) & both, 0U); /* the game's again */
    driveFor(2);
    tap(buttons::padLeft);
    CHECK_EQUAL(box().gear, 2);
    tap(buttons::r1, buttons::padLeft); /* a combination */
    tap(buttons::r1, buttons::r3);
    CHECK_EQUAL(box().gear, 2);
    uint32_t hidden = shoulders;
    for (int32_t i = 0; i < 40; i++) {
        hidden = drive(buttons::r1);
    }
    CHECK_EQUAL(hidden & buttons::r1, 0U);
    driveFor(2);
    CHECK_EQUAL(box().gear, 2);
}

/* They are held to drive, so the game may not lose one because of the other. */
TEST(aTapLeavesTheOtherButtonWithTheGame) {
    start(withShoulders);
    for (int32_t i = 0; i < 40; i++) {
        drive(buttons::l1);
    }
    for (const uint32_t also : {buttons::r1, buttons::r1, 0U, 0U}) {
        CHECK_EQUAL(drive(buttons::l1 | also) & (buttons::l1 | also), also);
    }
    CHECK_EQUAL(box().gear, 2);
    driveFor(2);
    CHECK_EQUAL(box().gear, 2);
}

/* As soon as it is clear that no tap comes of it. */
TEST(theGameGetsAHeldButtonBack) {
    const auto isBackAfter = [](auto change, uint32_t also = 0) {
        start(withShoulders);
        drive(buttons::r1);
        change();
        drive(buttons::r1 | also);
        const bool isBack = (drive(buttons::r1 | also) & buttons::r1) == 0 && (drive(buttons::r1) & buttons::r1) == 0;
        Seat::result = static_cast<uint32_t>(seats::driver);
        driveFor(2);
        return isBack && box().gear == 1;
    };
    CHECK(!isBackAfter([] {})); /* it can still be a tap */
    CHECK(isBackAfter([] {}, buttons::padUp));
    CHECK(isBackAfter([] {}, buttons::l3));
    CHECK(isBackAfter([] { isPhoneOpen = true; }));
    CHECK(isBackAfter([] { Seat::result = static_cast<uint32_t>(seats::passenger); }));
    start(withShoulders);
    drive(shoulders);
    drive(shoulders);
    CHECK_EQUAL(drive(shoulders) & shoulders, 0U);
}

/* From another device. In the menu, and with a hotkey, the player needs other buttons for it. */
void chooseOtherButtons() {
    ApiBox &api = test::game.host.shared->api;
    api.request = {.number = api.asked + 1, .call = ApiBox::Call::Press};
    copyText(api.request.path, "vehicles/driving_help");
    copyText(api.request.row, "shift_with");
    api.asked = api.request.number;
}

TEST(theOtherButtonsCanBeChosenWhileOneIsHeld) {
    for (const bool isFirst : {true, false}) { /* whether the D-pad was chosen before */
        const uint32_t held = isFirst ? buttons::padRight : buttons::r1;
        start(isFirst ? "manual_gears=1\n" : withShoulders);
        tap(held);
        drive(held);
        chooseOtherButtons();
        drive(held); /* chosen at the end of it */
        drive(held);
        CHECK_EQUAL(drive(held) & held, 0U);
        driveFor(2);
        CHECK_EQUAL(box().gear, 2);
        tap(held);
        CHECK_EQUAL(box().gear, 2);
        tap(isFirst ? buttons::r1 : buttons::padRight);
        CHECK_EQUAL(box().gear, 3);
    }
}

/* It takes the buttons that turn its pages, and the one that opens it. */
TEST(theButtonsOfTheQuickWheelChangeNoGear) {
    for (const bool isDpad : {true, false}) {
        constexpr uint32_t wheel = buttons::r3 | buttons::padLeft;
        const uint32_t first = isDpad ? buttons::padLeft : buttons::l1;
        start((isDpad ? "manual_gears=1\n" : withShoulders) + "quick_wheel_rows=player/god_mode\n");
        tap(isDpad ? buttons::padRight : buttons::r1);
        const int32_t before = box().gear;
        CHECK_EQUAL(before, 2);
        drive(first); /* and the rest of them a frame later */
        drive(first | wheel);
        CHECK(isQuickWheelOpen());
        drive(wheel);
        tap(buttons::r1, wheel);
        tap(buttons::l1, wheel);
        CHECK(isQuickWheelOpen());
        driveFor(3);
        CHECK(!isQuickWheelOpen());
        CHECK_EQUAL(box().gear, before);
    }
}

TEST(theButtonsOfThePhoneChangeNoGear) {
    start();
    isPhoneOpen = true;
    driveFor(2);
    CHECK_EQUAL(drive(buttons::padRight) & both, 0U);
    drive();
    tap(buttons::padRight);
    CHECK_EQUAL(box().gear, 1);
    isPhoneOpen = false;
    driveFor(2);
    tap(buttons::padRight);
    CHECK_EQUAL(box().gear, 2);
}

TEST(theButtonsOfTheMenuChangeNoGear) {
    start();
    test::press(test::openCombo);
    CHECK(isMenuOpen());
    drive();
    tap(buttons::padRight);
    CHECK_EQUAL(box().gear, 1);
    test::press(test::openCombo);
    drive();
    CHECK(!isMenuOpen());
    CHECK_EQUAL(box().gear, 1);
}

TEST(theGameDoesNotSeeTheButtonThatOpenedTheMenu) {
    start(withShoulders + "open_left=4\nopen_right=3\n"); /* L1 and Square */
    drive(buttons::l1);
    drive(buttons::l1 | buttons::square);
    drive(buttons::l1 | buttons::square);
    CHECK(isMenuOpen());
    for (int32_t i = 0; i < 20; i++) {
        CHECK((drive(buttons::l1) & buttons::l1) != 0); /* still held */
    }
    test::press(buttons::circle);
    driveFor(2);
    tap(buttons::r1);
    CHECK_EQUAL(box().gear, 2);
}

TEST(aLowerGearIsRefusedWhenTheEngineWouldBreak) {
    start();
    tap(buttons::padRight);
    tap(buttons::padRight);
    CHECK_EQUAL(box().gear, 3);
    engine.revs = 600.0F; /* times 2.5 / 1.8 */
    tap(buttons::padLeft);
    CHECK_EQUAL(box().gear, 3);
    engine.revs = 480.0F;
    tap(buttons::padLeft);
    CHECK_EQUAL(box().gear, 2);
}

TEST(l2StillGoesBackwardsAndR2ForwardsAgain) {
    start();
    tap(buttons::padRight);
    metres = 1.0F;
    automatic = 0;
    drive(buttons::l2);
    drive(buttons::l2);
    CHECK_EQUAL(box().gear, 0);
    metres = 4.0F;
    tap(buttons::padRight, buttons::l2);
    CHECK_EQUAL(box().gear, 0);
    automatic = 1;
    drive(buttons::r2);
    drive(buttons::r2);
    CHECK_EQUAL(box().gear, 1); /* and not the second one */
    automatic = 0;
    metres = 20.0F;
    drive(buttons::l2);
    CHECK_EQUAL(box().gear, 1); /* only once it nearly stands */
}

TEST(standingGoesBackToTheFirstGearWhenAsked) {
    for (const bool isAsked : {true, false}) {
        start(isAsked ? "manual_gears=1\n" : "manual_gears=1\nmanual_gears_first=0\n");
        tap(buttons::padRight);
        tap(buttons::padRight);
        metres = 0.0F;
        drive(buttons::r2); /* it starts */
        CHECK_EQUAL(box().gear, 3);
        drive();
        CHECK_EQUAL(box().gear, isAsked ? 1 : 3);
    }
}

/* A good start puts the vehicle into the second gear. */
TEST(followsAGearThatTheGameSetsByItself) {
    start();
    drive(buttons::r2);
    drive(buttons::r2);
    box().gear = 2;
    box().wanted = 2;
    drive(buttons::r2);
    CHECK_EQUAL(box().gear, 2);
    drive(buttons::r2);
    CHECK_EQUAL(box().gear, 2);
}

TEST(theGameGetsItsLimitsBack) {
    start();
    CHECK(!isFree(0) && isFree(1));
    sitIn(1);
    drive();
    CHECK(isFree(0) && !isFree(1));
    PedVehicle::result = 0; /* on foot */
    drive();
    CHECK(isFree(0) && isFree(1));
    sitIn(0);
    driveFor(2);
    CHECK(!isFree(0));
    Seat::result = static_cast<uint32_t>(seats::passenger);
    drive();
    CHECK(isFree(0));
    Seat::result = static_cast<uint32_t>(seats::driver);
    drive();
    CHECK(!isFree(0));
    setWaypoint();
    gadgets::autoDrive = true;
    gadgets::changeAutoDrive();
    test::frame();
    CHECK(gadgets::autoDrive); /* the game drives */
    CHECK(isFree(0));
    gadgets::autoDrive = false;
    gadgets::changeAutoDrive();
    drive();
    CHECK(!isFree(0));
}

/* The game gives the place of a vehicle that is gone to another one. */
TEST(theLimitsOfAnotherVehicleAreLeftAlone) {
    start();
    box().owner = Cars::object(1);
    box().highest = 4;
    box().lowest = 0;
    test::frames(3);
    CHECK_EQUAL(box().highest, 4);
    CHECK_EQUAL(box().lowest, 0);
    PedVehicle::result = 0;
    test::frames(3);
    CHECK_EQUAL(box().highest, 4);
}

/* It makes another list when a save is loaded, and the memory of the old one is for something else. */
TEST(aListThatIsGoneIsLeftAlone) {
    static GearboxData others[room];
    start();
    list.first = others;
    PedVehicle::result = 0;
    test::frames(3);
    CHECK_EQUAL(box().highest, 1);
    CHECK_EQUAL(box().lowest, 1);
}

/* It can look odd for a moment while the game changes gears. That does not start anew. */
TEST(aGearboxInTheMiddleOfAChangeIsLeftAsItIs) {
    start();
    tap(buttons::padRight);
    box().ratio = -3.0F;
    test::frame();
    CHECK_EQUAL(box().highest, 2);
    CHECK_EQUAL(box().lowest, 2);
}

/* Then the game keeps its buttons too. */
TEST(nothingHappensWithoutGearsToChange) {
    const auto isLeftAlone = [](auto change) {
        start("");
        change();
        const int32_t highest = box().highest;
        test::openMenu();
        rows::choose("Manual gears");
        test::press(test::openCombo);
        test::frames(3);
        return box().highest == highest && (test::frame(buttons::padLeft) & both) == 0;
    };
    CHECK(!isLeftAlone([] {}));
    CHECK(isLeftAlone([] { gears.isElectric = 1; }));
    CHECK(isLeftAlone([] { box().highest = 90; })); /* another version of the game keeps something else there */
    CHECK(isLeftAlone([] { box().lowest = -5; }));
    CHECK(isLeftAlone([] { list.size = 0x110; }));
    CHECK(isLeftAlone([] { test::remove(menu::addresses::gearboxList); }));
}
