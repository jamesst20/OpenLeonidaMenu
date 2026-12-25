#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/controls.hpp"
#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/page_tree.hpp"

#include <string_view>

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

    /* Presses Triangle on a row of the page "Inner Page" or the first one. */
    static void add(const char *label, bool isInner = true) {
        test::openMenu();
        if (isInner) {
            CHECK(test::choose("Inner"));
        }
        CHECK(test::select(label));
        test::press(buttons::triangle);
        if (isInner) {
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
    CHECK(says("Flag is on the quick wheel (1/8)"));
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

TEST(aPageOnTheWheelOpensTheMenuThere) {
    const Wheel wheel;
    Wheel::add("Inner", false);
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
    CHECK(test::game.help.find("The quick wheel is empty") != std::string::npos);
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
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">Flag is on the quick wheel (1/8): R3 + D-pad Left shows it<"));
    test::game.clock += 5'000'000;
    test::frame();
    test::frame();
    CHECK(!says("quick wheel"));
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
        test::openMenu();
        CHECK(test::choose("Inner"));
        test::press(buttons::triangle);
        CHECK(says("do something else"));
        test::press(test::openCombo);
        test::press(test::openCombo);
        CHECK(isMenuOpen());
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

TEST(triangleTakesARowOffAgain) {
    const Wheel wheel;
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::shows(">To wheel<"));
    CHECK_EQUAL(test::frame(buttons::triangle) & buttons::triangle, buttons::triangle);
    test::frames(2);
    CHECK(test::shows(">Off wheel<"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(test::shows(">To wheel<"));
    CHECK(says("off the quick wheel"));
}

TEST(someRowsCannotGoOnTheWheel) {
    const Wheel wheel;
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Speed"));
    test::frame();
    CHECK(!test::shows(">To wheel<"));
    test::press(buttons::triangle);
    CHECK(says("This row cannot go on the quick wheel"));
    test::press(buttons::circle);
    CHECK(test::choose("Pictures"));
    test::press(buttons::triangle);
    CHECK(says("cannot go on"));
    test::press(buttons::circle);
    CHECK(test::choose("Wheel"));
    CHECK(test::select("Hold to open"));
    test::press(buttons::triangle);
    CHECK(says("cannot go on"));
}

TEST(theRingHasASliceForEachRow) {
    const Wheel wheel;
    Wheel::add("Flag");
    Wheel::add("Inner", false);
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

TEST(aFullWheelSaysSo) {
    const std::string saved = "quick_wheel=" + std::string(96, '1') + "\n";
    const Wheel wheel(saved.c_str());
    test::openMenu();
    CHECK(test::choose("Inner"));
    test::press(buttons::triangle);
    CHECK(says("full (8/8)"));
}

TEST(thePageOfTheWheel) {
    const Wheel wheel;
    test::openMenu();
    CHECK(test::choose("Wheel"));
    test::frame();
    CHECK(test::shows(">Empty: Triangle on any row adds it<"));
    CHECK(test::shows(">Free<"));
    test::press(buttons::circle);
    test::press(test::openCombo);
    Wheel::add("Flag");
    Wheel::add("Inner", false);
    test::openMenu();
    CHECK(test::choose("Wheel"));
    test::frame();
    CHECK(test::shows(">Clockwise from the top<"));

    /* The first one goes to the end. */
    CHECK(test::choose("Flag"));
    test::frame();
    CHECK(test::shows(">Moving<"));
    CHECK(test::shows(">Take off<"));
    CHECK(test::choose("Inner"));
    test::frame();
    CHECK(!test::shows(">Moving<"));
    test::press(test::openCombo);
    Wheel::open();
    Wheel::pointAndLetGo(down);
    CHECK(!test::flag);

    test::openMenu();
    CHECK(test::select("Inner"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(!test::shows(">Inner<"));
    CHECK(test::shows(">Flag<"));
    test::press(test::openCombo);
    Wheel::open();
    Wheel::pointAndLetGo(up);
    CHECK(test::flag);
}

TEST(aFoundRowOfTheWheelStaysInItsPlace) {
    const Wheel wheel;
    fake::Keyboard::use();
    Wheel::add("Flag");
    Wheel::add("Inner", false);
    test::openMenu();
    CHECK(test::choose("Wheel"));
    test::press(buttons::r3);
    fake::Keyboard::confirm("flag");
    test::press(buttons::cross);
    CHECK(says("Now press Cross on the row whose place it takes"));
    test::press(buttons::cross);
    test::press(test::openCombo);
    Wheel::open();
    Wheel::pointAndLetGo(up);
    CHECK(!test::flag);
}

TEST(aRowThatIsGoneHasNoSlice) {
    const std::string saved = "quick_wheel=000001000001" + std::string(84, '0') + "\n";
    const Wheel wheel(saved.c_str());
    test::frame(buttons::r3);
    test::frame(hold);
    CHECK(!isQuickWheelOpen());
    test::frame();
    Wheel::add("Flag");
    CHECK(says("(2/8)"));
    Wheel::open();
    Wheel::pointAndLetGo(down);
    CHECK(!test::flag);

    /* It stays saved, and can be taken off. */
    test::openMenu();
    CHECK(test::choose("Wheel"));
    CHECK(test::select("No longer in the menu"));
    test::press(buttons::triangle);
    test::frame();
    CHECK(!test::shows(">No longer in the menu<"));
}

TEST(aRowFromASearchGoesOnTheWheel) {
    const Wheel wheel;
    fake::Keyboard::use();
    test::openMenu();
    test::press(buttons::r3);
    fake::Keyboard::confirm("flag");
    test::press(buttons::triangle);
    test::press(test::openCombo);
    Wheel::open();
    Wheel::pointAndLetGo(up);
    CHECK(!test::flag);
}

TEST(aMenuWithoutTheWheelKeepsTheButtons) {
    test::start(("quick_wheel=000001000001" + std::string(84, '0') + "\n").c_str());
    test::frame(buttons::r3);
    CHECK_EQUAL(test::frame(hold), 0U);
    CHECK(!isQuickWheelOpen());
    test::frame();
    test::openMenu();
    CHECK_EQUAL(test::frame(buttons::triangle) & buttons::triangle, 0U);
}

/* --- Finding rows ---------------------------------------------------------------------------- */

namespace {

bool first;
bool second;
int32_t openings;
extern const Page rootPage;
constexpr Item leafItems[] = {Toggle("Same", first), Section("Other"), Toggle("Same", second)};
constexpr Page leafPage = {
    .title = "Leaf",
    .items = leafItems,
    .opened = [](const Page & /*page*/) { openings++; },
    .hasFixedRows = true,
};
constexpr Page changingPage = {
    .title = "Changing",
    .items = leafItems,
    .opened = [](const Page & /*page*/) { openings++; },
};
constexpr Item branchItems[] = {Submenu("Back", rootPage), Submenu("Leaf", leafPage)};
constexpr Page branchPage = {.title = "Branch", .items = branchItems};
constexpr Item rootItems[] = {
    Section("Pages"),
    Submenu("Changing", changingPage),
    Submenu("Branch", branchPage),
    Submenu("Again", branchPage),
};
constexpr Page rootPage = {.title = "Root", .items = rootItems};

} // namespace

TEST(findsARowByItsPageAndLabel) {
    openings = 0;
    const FoundRow row = findRow(rootPage, keyOf(leafPage, leafItems[2]));
    CHECK(row.page == &leafPage);
    CHECK(row.item == &leafItems[2]);
    CHECK_EQUAL(row.stepCount, 2);
    CHECK_EQUAL(row.steps[0], 2);
    CHECK_EQUAL(row.steps[1], 1);
    CHECK(findRow(rootPage, keyOf(leafPage, leafItems[0])).item == leafItems);
    CHECK(!findRow(rootPage, keyOf(changingPage, leafItems[0])));
    CHECK(!findRow(rootPage, {}));
    CHECK_EQUAL(openings, 0);
}
