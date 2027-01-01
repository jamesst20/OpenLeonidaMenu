#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"
#include "row_path_text.hpp"

#include "core/controls.hpp"
#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/wheel.hpp"
#include "core/wheel_rows.hpp"

#include <algorithm>
#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace ol;

namespace {

constexpr uint32_t left = buttons::padLeft;
constexpr uint32_t hold = buttons::r3 | left;
constexpr Stick up = {.x = 0, .y = -128};
constexpr Stick down = {.x = 0, .y = 127};
constexpr Stick right = {.x = 127, .y = 0};

int32_t health;

/* A menu that has the wheel, with nothing on it at first. */
class Wheel {
  public:
    explicit Wheel(const char *settings = "button_hints=1\n") {
        test::useQuickWheel(true);
        test::start(settings);
        health = 100;
        test::put(natives::entityHealth, +[](NativeContext *context) { context->result[0].i = health; });
        test::frame();
    }

    Wheel(const Wheel &) = delete;
    Wheel &operator=(const Wheel &) = delete;

    ~Wheel() {
        test::frame();
        test::useQuickWheel(false);
    }

    /* Presses Triangle on a row of a page, or with nullptr of the first one. */
    static void add(const char *label, const char *page = "Inner") {
        test::openMenu();
        if (page) {
            CHECK(test::choose(page));
        }
        CHECK(test::select(label));
        test::press(buttons::triangle);
        CHECK(test::choose("Quick wheel"));
        CHECK(isArrangingWheel());
        test::press(buttons::cross);
        CHECK(!isArrangingWheel());
        test::press(buttons::circle);
        if (page) {
            test::press(buttons::circle);
        }
        test::press(test::openCombo);
        CHECK(!isMenuOpen());
    }

    static void open() {
        test::frame(buttons::r3);
        test::frame(hold);
        CHECK(isQuickWheelOpen());
    }

    static void pointAndLetGo(const Stick &stick) {
        test::frame(left, stick);
        test::frame();
    }
};

/* Settings with so many pages full of rows. None of them is in the menu. */
std::string fullPages(int32_t count) {
    std::string settings;
    for (int32_t page = 1; page <= count; page++) {
        settings += page == 1 ? "quick_wheel_rows=" : "quick_wheel_rows_" + std::to_string(page) + "=";
        for (int32_t row = 1; row <= mostSlices; row++) {
            settings += (row == 1 ? "garage/row_" : "|garage/row_") + std::to_string(page) + "_" + std::to_string(row);
        }
        settings += "\n";
    }
    return settings;
}

/* Whether the menu shows a message with this in it. */
bool says(std::string_view text) {
    const char *const notice = currentNotice();
    return notice && std::string_view(notice).find(text) != std::string_view::npos;
}

/* Whether the game got the stick in the last frame. */
bool seesRightStick() {
    return test::game.seenStick.x != 0 || test::game.seenStick.y != 0;
}

} // namespace

TEST(aSwitchOnTheWheel) {
    const Wheel wheel;
    Wheel::add("Flag");
    CHECK(test::flag);

    Wheel::open();
    CHECK(test::shows(">Quick wheel<"));
    CHECK(test::shows(">Flag<"));
    CHECK(!test::shows(">Empty<"));
    test::frame(left, down); /* the only one is all around */
    CHECK(test::shows(">Let go to switch it off<"));
    test::frame();
    CHECK(!isQuickWheelOpen());
    CHECK(!test::flag);
    CHECK(test::shows(">Flag: Off<"));
    test::game.clock += 2'000'000;
    test::frame();
    test::frame();
    CHECK(!test::shows(">Flag: Off<"));
    test::frame();
    CHECK(!test::shows(">Quick wheel<"));
    CHECK(test::game.saved.find("flag=0\n") != std::string::npos);
}

TEST(aSwitchForSeveralOnTheWheel) {
    const Wheel wheel;
    test::frontDoor = true;
    test::rearDoor = false;
    Wheel::add("Both", "Doors");
    Wheel::open();
    CHECK(test::shows(">Partial<"));
    test::frame(left, down);
    CHECK(test::shows(">Let go to switch it on<"));
    test::frame();
    CHECK(test::rearDoor);
    CHECK(test::shows(">Both: On<"));
}

TEST(theWheelIsKeptInTheSettings) {
    std::string saved;
    {
        const Wheel wheel;
        Wheel::add("Flag");
        saved = test::game.saved;
    }
    const Wheel wheel(saved.c_str());
    Wheel::open();
    Wheel::pointAndLetGo(up);
    CHECK(!test::flag);
}

TEST(theWheelLeavesTheHudWithTheMenu) {
    const Wheel wheel;
    Wheel::add("Flag");
    Wheel::open();
    const size_t inHud = fakeGfx.objects[0].children.size();
    test::onStop = nullptr;
    test::game.host.shared->leave.isAsked = 1;
    test::frames(100);
    CHECK(inHud > 0);
    CHECK_EQUAL(fakeGfx.objects[0].children.size(), 0);
    CHECK_EQUAL(fakeGfx.keptValues, 0);
}

TEST(aPageOnTheWheelOpensTheMenuThere) {
    const Wheel wheel;
    Wheel::add("Inner", nullptr);
    Wheel::open();
    test::frame(left, up);
    CHECK(test::shows(">Let go to open<"));
    test::frame();
    CHECK(isMenuOpen());
    test::frame();
    CHECK(test::shows(">Inner Page<"));
    test::press(buttons::circle);
    CHECK(test::shows(">Main Page<"));
    CHECK(isMenuOpen());
}

TEST(theGameDoesNotSeeWhatOpensTheWheel) {
    const Wheel wheel;
    test::frame(buttons::r3);
    CHECK_EQUAL(test::frame(hold), hold); /* there is nothing on it */
    CHECK(!padInput().isPressed(left));
    CHECK(!isQuickWheelOpen());
    CHECK(test::game.message.find("The quick wheel is empty") != std::string::npos);
    test::frame();
    Wheel::add("Flag");

    test::frame(buttons::r3);
    CHECK_EQUAL(test::frame(hold), hold);
    constexpr uint32_t driving = buttons::r2 | buttons::l2;
    CHECK_EQUAL(test::frame(left | driving, right) & (left | driving), left);
    CHECK(!seesRightStick());
    CHECK(!padInput().isHeld(hold));
    CHECK_EQUAL(padInput().rightStick.x, 0);

    /* A stick that is still tilted does not turn the camera at once. */
    test::frame(0, right);
    test::frame(0, right);
    CHECK(!seesRightStick());
    test::frame();
    test::frame();
    test::frame(0, right);
    CHECK(seesRightStick());
    CHECK_EQUAL(padInput().rightStick.x, 127);
}

TEST(aMessageTakesThePlaceOfTheExplanation) {
    const Wheel wheel("show_explanations=0\n");
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Flag"));
    showNotice("Something happened");
    test::frame();
    test::frame();
    CHECK(test::shows(">Something happened<"));
    test::game.clock += 5'000'000;
    test::frame();
    test::frame();
    CHECK(!says("Something happened"));
}

TEST(aSliceStaysChosenWithoutTheStick) {
    const Wheel wheel;
    Wheel::add("Flag");
    Wheel::open();
    for (int32_t i = 0; i < 10; i++) {
        test::frame(left);
    }
    test::frame();
    CHECK(!isQuickWheelOpen());
    CHECK(test::flag); /* nothing was chosen */

    Wheel::open();
    test::frame(left, up);
    for (int32_t i = 0; i < 100; i++) {
        test::frame(left);
    }
    CHECK(test::shows(">Let go to switch it off<"));
    test::frame();
    CHECK(!test::flag);

    /* The next time, nothing is chosen at first. */
    Wheel::open();
    test::frame();
    CHECK(!test::flag);
}

TEST(theWheelClosesWithoutUsingAnything) {
    const Wheel wheel;
    Wheel::add("Flag");
    const auto closes = [](auto &&act) {
        Wheel::open();
        test::frame(left, up);
        act();
        CHECK(!isQuickWheelOpen());
        test::frame(left, up);
        test::frame();
        test::frame();
        CHECK(test::flag);
        CHECK(!isQuickWheelOpen());
    };
    closes([] { CHECK_EQUAL(test::frame(left | buttons::circle, up) & buttons::circle, buttons::circle); });
    closes([] { CHECK_EQUAL(test::frame(left | buttons::options, up) & buttons::options, 0U); });
    closes([] {
        health = 0;
        test::frame(left, up);
        health = 100;
    });
    closes([] {
        test::game.clock += 5'000'000; /* the pause menu */
        test::frame();
    });
    closes([] {
        test::game.isHudVisible = false; /* a scene */
        for (int32_t i = 0; i < 40; i++) {
            test::frame(left, up);
        }
        test::game.isHudVisible = true;
    });
    closes([] {
        test::frame(left | test::openCombo, up);
        CHECK(isMenuOpen());
        test::frame();
        test::press(test::openCombo);
        CHECK(!isMenuOpen());
    });
    closes([] {
        test::game.loading = 1;
        test::frame(left, up);
        test::game.loading = 0;
        test::frames(60);
    });
}

TEST(theWheelDoesNotOpenBehindTheMenu) {
    const Wheel wheel;
    Wheel::add("Flag");
    test::openMenu();
    test::press(hold);
    CHECK(!isQuickWheelOpen());
    CHECK(isMenuOpen());
}

TEST(whatElseUsesTheButtonsGoesFirst) {
    {
        const Wheel wheel("quick_wheel_button=3\n"); /* what opens the menu */
        CHECK(says("The quick wheel is on R3 + D-pad Left now"));
        test::openMenu();
        CHECK(!isQuickWheelOpen());
    }
    const Wheel wheel;
    Wheel::add("Flag");
    hideWhileHeld(buttons::r3, left);
    test::frame();
    test::frame(buttons::r3);
    test::frame(hold);
    CHECK(!isQuickWheelOpen());
    CHECK(padInput().isPressed(left));
    hideWhileHeld(0, 0);
}

TEST(theWheelsButtonsSkipThoseOfTheMenu) {
    const Wheel wheel;
    test::openMenu();
    CHECK(test::choose("Wheel"));
    CHECK(test::select("Hold to open"));
    for (const char *name : {"R3 + D-pad Down", "R3 + D-pad Up", "R3 + D-pad Left"}) {
        test::press(buttons::padRight);
        test::frame();
        CHECK(test::shows(name));
    }
    test::press(buttons::padLeft);
    test::frame();
    CHECK(test::shows("R3 + D-pad Up"));
}

TEST(theWheelsButtonsSkipThoseThatOthersUse) {
    const Wheel wheel;
    constexpr UsedButtons used[] = {{.buttons = buttons::r3 | buttons::padDown},
                                    {.buttons = buttons::r3 | buttons::padLeft}};
    CHECK_EQUAL(quickWheelButtons(), buttons::r3 | buttons::padLeft);
    keepButtonsFree(used);
    test::frame();
    CHECK_EQUAL(quickWheelButtons(), buttons::r3 | buttons::padLeft); /* it had them first */
    test::openMenu();
    CHECK(test::choose("Wheel"));
    CHECK(test::select("Hold to open"));
    test::press(buttons::padRight);
    CHECK_EQUAL(quickWheelButtons(), buttons::r3 | buttons::padUp);
    test::press(buttons::padRight); /* no others are free */
    CHECK_EQUAL(quickWheelButtons(), buttons::r3 | buttons::padUp);
    CHECK(says("The other buttons are already in use."));
    keepButtonsFree({});
    test::press(buttons::padRight);
    CHECK_EQUAL(quickWheelButtons(), buttons::r3 | buttons::padLeft);
}

TEST(theHintTellsWhatCanBeAdded) {
    const Wheel wheel;
    test::openMenu();
    CHECK(test::choose("Inner"));
    test::frame();
    CHECK(test::shows(">Add to<"));
    CHECK_EQUAL(test::frame(buttons::triangle) & buttons::triangle, buttons::triangle);
    test::frames(2);
    CHECK(test::shows(">Add to: Flag<"));
    CHECK(test::shows(">Off, 0 of 40 used<"));
    CHECK(!test::shows(">Hotkey<")); /* this menu only has the wheel */
    test::press(buttons::circle);
    CHECK(test::select("Speed"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Not for a number<"));
    CHECK(test::choose("Quick wheel"));
    CHECK(!isArrangingWheel());
}

TEST(theRingHasASliceForEachRow) {
    const Wheel wheel;
    Wheel::add("Flag");
    Wheel::add("Inner", nullptr);
    Wheel::open();
    test::frame(left, right);
    CHECK(test::shows(">Let go to open<")); /* the lower half begins there */
    test::frame(left, up);
    CHECK(test::shows(">Let go to switch it off<"));
    test::frame(left, down);
    test::frame();
    CHECK(isMenuOpen());
    CHECK(test::flag);
}

TEST(theWheelOpensInEitherOrder) {
    const Wheel wheel;
    Wheel::add("Flag");
    CHECK_EQUAL(test::frame(left), 0U); /* on its own it belongs to the game */
    CHECK_EQUAL(test::frame(hold), hold);
    CHECK(isQuickWheelOpen());
    Wheel::pointAndLetGo(up);
    CHECK(!isQuickWheelOpen());
    CHECK(!test::flag);
}

TEST(theRowsOfTheWheelCanBeArranged) {
    const Wheel wheel;
    Wheel::add("Flag");
    Wheel::add("Inner", nullptr);
    test::openMenu();
    CHECK(test::choose("Wheel"));
    test::frame();
    CHECK(test::shows(">2 of 40<"));
    CHECK(test::choose("Arrange the wheel"));
    test::frames(3);
    CHECK(test::shows(">Left / Right: move it<"));
    CHECK(!test::shows(">Arrange the wheel<")); /* the menu makes room */
    test::frame(0, up);
    CHECK(!seesRightStick());

    test::press(buttons::padRight); /* the first one becomes the second */
    CHECK_EQUAL(wheelRows.on(0).at(0), RowPath("inner"));
    CHECK_EQUAL(wheelRows.on(0).at(1), RowPath("inner/flag"));
    test::press(buttons::padRight); /* and goes on at the top */
    CHECK_EQUAL(wheelRows.on(0).at(0), RowPath("inner/flag"));
    test::press(buttons::padDown); /* the other one */
    test::press(buttons::square);
    CHECK_EQUAL(wheelRows.on(0).size(), 1);
    CHECK(isArrangingWheel());
    test::press(buttons::square);
    CHECK_EQUAL(wheelRows.on(0).size(), 0);
    CHECK(!isArrangingWheel());
    CHECK(isMenuOpen());
    test::frame();
    CHECK(test::shows(">0 of 40<"));
    CHECK(test::choose("Arrange the wheel"));
    CHECK(says("The wheel is empty"));
}

TEST(arrangingEndsWithTheMenu) {
    const Wheel wheel;
    Wheel::add("Flag");
    test::openMenu();
    CHECK(test::choose("Wheel"));
    CHECK(test::choose("Arrange the wheel"));
    CHECK(isArrangingWheel());
    test::press(test::openCombo);
    CHECK(!isArrangingWheel());
    CHECK(!isMenuOpen());
    Wheel::open();
}

TEST(aRowTakesThePlaceOfAnotherOnAFullWheel) {
    const Wheel wheel(fullPages(5).c_str());
    test::openMenu();
    CHECK(test::choose("Inner"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Off, 40 of 40 used<"));
    CHECK(test::choose("Quick wheel"));
    test::frame();
    CHECK(test::shows(">Full: choose a place for<"));
    CHECK(test::shows(">L1 / R1: page 1<"));
    test::press(buttons::cross); /* none is chosen yet */
    CHECK(!wheelRows.find(RowPath("inner/flag")));
    test::press(buttons::r1);
    CHECK(test::shows(">L1 / R1: page 2<"));
    test::press(buttons::cross); /* nor on the other page */
    CHECK(!wheelRows.find(RowPath("inner/flag")));
    test::press(buttons::padDown);
    test::press(buttons::padDown);
    CHECK(test::shows(">Cross: put here<"));
    test::press(buttons::cross);
    CHECK_EQUAL(wheelRows.on(1).at(1), RowPath("inner/flag"));
    CHECK_EQUAL(wheelRows.size(), 40);
    CHECK(!wheelRows.find(RowPath("garage/row_2_2")));
    CHECK(test::shows(">Left / Right: move it<"));
    CHECK(test::shows(">Flag<"));
    test::press(buttons::circle);
    CHECK(!isArrangingWheel());
}

TEST(aRowThatIsGoneHasNoSlice) {
    const Wheel wheel("quick_wheel_rows=garage/gone|inner/flag\n");
    Wheel::open();
    Wheel::pointAndLetGo(down); /* the only one is all around */
    CHECK(!test::flag);

    /* It stays saved, and can be taken off. */
    test::openMenu();
    CHECK(test::choose("Wheel"));
    CHECK(test::choose("Arrange the wheel"));
    test::frame();
    CHECK(test::shows("Gone (not there now)"));
    test::press(buttons::square);
    CHECK_EQUAL(wheelRows.on(0).size(), 1);
}

TEST(aRowFromASearchGoesOnTheWheel) {
    const Wheel wheel;
    fake::Keyboard::use();
    test::openMenu();
    test::press(buttons::r3);
    fake::Keyboard::confirm("flag");
    test::press(buttons::triangle);
    CHECK(test::choose("Quick wheel"));
    test::press(buttons::cross);
    CHECK_EQUAL(wheelRows.on(0).at(0), RowPath("inner/flag"));
    test::press(test::openCombo);
    Wheel::open();
    Wheel::pointAndLetGo(up);
    CHECK(!test::flag);
}

TEST(aCarOnTheWheelStaysTheSameCar) {
    const Wheel wheel("quick_wheel_rows=garage/slow/truck|harbor/small/canoe\n");
    test::car = 0;
    Wheel::open();
    CHECK(test::shows(">Truck<"));
    Wheel::pointAndLetGo(up);
    CHECK_EQUAL(test::car, 22U);
    Wheel::open();
    Wheel::pointAndLetGo(down);
    CHECK_EQUAL(test::car, 1031U);
}

TEST(aMenuWithoutTheWheelKeepsTheButtons) {
    test::start("quick_wheel_rows=inner/flag\n");
    test::frame(buttons::r3);
    CHECK_EQUAL(test::frame(hold), 0U);
    CHECK(!isQuickWheelOpen());
    test::frame();
    test::openMenu();
    CHECK_EQUAL(test::frame(buttons::triangle) & buttons::triangle, 0U);
}

/* --- Pages ----------------------------------------------------------------------------------- */

namespace {

const char *const twoPages = "quick_wheel_rows=inner/flag|garage/slow/truck\nquick_wheel_rows_3=harbor/small/canoe\n";

} // namespace

TEST(theWheelHasPages) {
    const Wheel wheel(twoPages);
    test::car = 0;
    Wheel::open();
    CHECK(test::shows(">L1 / R1: page 1<"));
    CHECK(test::shows(">Truck<"));
    test::frame(left | buttons::r1); /* skips the empty one */
    test::frame(left);
    CHECK(test::shows(">L1 / R1: page 3<"));
    CHECK(test::shows(">Canoe<"));
    CHECK(!test::shows(">Truck<"));
    test::frame(left | buttons::r1); /* on to the first one */
    test::frame(left);
    CHECK(test::shows(">L1 / R1: page 1<"));
    test::frame(left | buttons::l1); /* and back */
    Wheel::pointAndLetGo(up);
    CHECK_EQUAL(test::car, 1031U);

    /* It opens where it was. */
    Wheel::open();
    CHECK(test::shows(">Canoe<"));
}

TEST(nothingIsChosenOnAnotherPage) {
    const Wheel wheel(twoPages);
    test::car = 0;
    Wheel::open();
    test::frame(left, down);
    CHECK(test::shows(">Let go to use it<"));
    test::frame(left | buttons::r1);
    test::frame(left);
    CHECK(test::shows(">Point with the right stick<"));
    test::frame();
    CHECK(!isQuickWheelOpen());
    CHECK_EQUAL(test::car, 0U);

    /* A stick that is still tilted chooses there. */
    Wheel::open();
    test::frame(left | buttons::r1, down);
    test::frame(left, down);
    CHECK(test::shows(">Truck<"));
    test::frame();
    CHECK_EQUAL(test::car, 22U);
}

TEST(lettingGoCountsForThePageThatWasShown) {
    const Wheel wheel(twoPages);
    test::car = 0;
    Wheel::open();
    test::frame(left, down);
    test::frame(buttons::r1);
    CHECK(!isQuickWheelOpen());
    CHECK_EQUAL(test::car, 22U);
}

TEST(theGameDoesNotSeeTheButtonsForThePages) {
    const Wheel wheel(twoPages);
    constexpr uint32_t both = buttons::l1 | buttons::r1;
    CHECK_EQUAL(test::frame(both) & both, 0U);
    test::frame();
    Wheel::open();
    CHECK_EQUAL(test::frame(left | buttons::r1) & buttons::r1, buttons::r1);
    CHECK(!padInput().isHeld(buttons::r1));
    CHECK(!padInput().isPressed(buttons::r1));
    CHECK_EQUAL(test::frame(left | buttons::l1) & buttons::l1, buttons::l1);
    CHECK(!padInput().isPressed(buttons::l1));

    /* One that is still held when the wheel closes stays hidden until it is let go of. */
    test::frame(left | buttons::circle | buttons::r1);
    CHECK(!isQuickWheelOpen());
    CHECK_EQUAL(test::frame(buttons::r1) & both, buttons::r1);
    CHECK(!padInput().isHeld(buttons::r1));
    test::frame();
    CHECK_EQUAL(test::frame(buttons::r1) & both, 0U);
    CHECK(padInput().isPressed(buttons::r1));
}

TEST(aSinglePageHasNoNumber) {
    const Wheel wheel("quick_wheel_rows=inner/flag\nquick_wheel_rows_2=garage/gone\n");
    Wheel::open();
    CHECK(!test::shows("L1 / R1"));
    test::frame(left, up);
    test::frame(left | buttons::r1); /* there is nowhere to go, so the choice stays */
    test::frame(left);
    CHECK(test::shows(">Let go to switch it off<"));
    test::frame(left | buttons::circle);
    test::frame();
    CHECK(test::flag);
}

TEST(theWheelOpensOnAPageWithRows) {
    const Wheel wheel("quick_wheel_rows=garage/gone\nquick_wheel_rows_4=inner/flag\n");
    Wheel::open();
    CHECK(test::shows(">Flag<"));
    Wheel::pointAndLetGo(up);
    CHECK(!test::flag);
}

TEST(aNewRowGoesToTheNextPageWithRoom) {
    const Wheel wheel(fullPages(2).c_str());
    Wheel::add("Flag");
    CHECK_EQUAL(wheelRows.on(2).at(0), RowPath("inner/flag"));
    CHECK(test::game.saved.find("quick_wheel_rows_3=inner/flag\n") != std::string::npos);
    CHECK(test::game.saved.find("quick_wheel_rows=garage/row_1_1|garage/row_1_2|") != std::string::npos);

    /* That page was shown last. */
    Wheel::add("Inner", nullptr);
    CHECK_EQUAL(wheelRows.on(2).at(1), RowPath("inner"));
}

TEST(aNewRowGoesToTheShownPage) {
    const Wheel wheel("quick_wheel_rows=inner\n");
    test::openMenu();
    CHECK(test::choose("Wheel"));
    CHECK(test::choose("Arrange the wheel"));
    test::press(buttons::l1);
    CHECK(test::shows(">Nothing on this page<"));
    CHECK(test::shows(">L1 / R1: page 5<"));
    for (const uint32_t button : {buttons::padDown, buttons::padRight, buttons::square}) {
        test::press(button);
    }
    test::frame(0, up);
    CHECK(isArrangingWheel());
    test::press(buttons::cross);
    CHECK(!isArrangingWheel());
    test::press(test::openCombo);
    test::openMenu();
    test::press(buttons::circle);
    test::press(test::openCombo);
    Wheel::add("Flag");
    CHECK_EQUAL(wheelRows.on(4).at(0), RowPath("inner/flag"));
    CHECK_EQUAL(wheelRows.on(0).size(), 1);
}

TEST(rowsAreArrangedOnEveryPage) {
    const Wheel wheel("quick_wheel_rows=inner\nquick_wheel_rows_2=inner/flag|garage/slow/truck|harbor/small/canoe\n");
    test::openMenu();
    CHECK(test::choose("Wheel"));
    test::frame();
    CHECK(test::shows(">4 of 40<"));
    CHECK(test::choose("Arrange the wheel"));
    CHECK_EQUAL(test::frame(buttons::r1) & buttons::r1, buttons::r1);
    test::frame();
    CHECK(test::shows(">L1 / R1: page 2<"));
    test::press(buttons::padRight);
    CHECK_EQUAL(wheelRows.on(1).at(0), RowPath("garage/slow/truck"));
    CHECK_EQUAL(wheelRows.on(1).at(1), RowPath("inner/flag"));
    CHECK_EQUAL(wheelRows.on(1).at(2), RowPath("harbor/small/canoe"));
    for (int32_t i = 0; i < 3; i++) {
        test::press(buttons::square);
    }
    CHECK_EQUAL(wheelRows.on(1).size(), 0);
    CHECK(isArrangingWheel()); /* the first page still has a row */
    CHECK(test::shows(">Nothing on this page<"));
    test::press(buttons::l1);
    CHECK(test::shows(">Inner<"));
    test::press(buttons::square);
    CHECK_EQUAL(wheelRows.size(), 0);
    CHECK(!isArrangingWheel());
}

TEST(aRowKeepsItsPageWhenItIsAddedAgain) {
    const Wheel wheel("quick_wheel_rows=inner\nquick_wheel_rows_2=garage/slow/truck|inner/flag\n");
    test::openMenu();
    CHECK(test::choose("Inner"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">On, 3 of 40 used<"));
    CHECK(test::choose("Quick wheel"));
    test::frame();
    CHECK(test::shows(">L1 / R1: page 2<"));
    test::press(buttons::square); /* it is chosen at once */
    CHECK(!wheelRows.find(RowPath("inner/flag")));
    CHECK_EQUAL(wheelRows.size(), 2);
}

/* Moves rows as if they were in one list, and compares with one that is. */
TEST(placesAmongAllPagesAreThoseOfOneList) {
    const Wheel wheel;
    const auto nameOf = [](uint32_t number) { return "row_" + std::to_string(number); };
    std::minstd_rand random(7);
    for (int32_t round = 0; round < 40; round++) {
        std::vector<std::string> expected;
        for (int32_t page = 0; page < wheelPageCount; page++) {
            while (wheelRows.on(page).size() > 0) {
                wheelRows.on(page).remove(0);
            }
            const uint32_t size = round == 0 ? mostSlices : random() % (mostSlices + 1);
            for (uint32_t i = 0; i < size; i++) {
                expected.push_back(nameOf(static_cast<uint32_t>(expected.size())));
                wheelRows.on(page).add(RowPath(expected.back().c_str()));
            }
        }
        for (int32_t step = 0; step < 60; step++) {
            const std::string row = nameOf(random() % 50);
            const uint32_t place = random() % 45;
            const auto before = std::ranges::find(expected, row);
            const bool fits = before != expected.end() || expected.size() < size_t{mostOnWheel};
            CHECK_EQUAL(wheelRows.putAmongAll(RowPath(row.c_str()), static_cast<int32_t>(place)), fits);
            if (fits) {
                if (before != expected.end()) {
                    expected.erase(before);
                }
                expected.insert(expected.begin() + std::min<ptrdiff_t>(place, std::ssize(expected)), row);
            }
            std::vector<std::string> now;
            for (int32_t page = 0; page < wheelPageCount; page++) {
                for (int32_t i = 0; i < wheelRows.on(page).size(); i++) {
                    now.emplace_back(wheelRows.on(page).at(i).text);
                }
            }
            CHECK(now == expected);
        }
    }
}
