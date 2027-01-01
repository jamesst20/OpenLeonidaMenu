#include "check.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"
#include "row_path_text.hpp"

#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/pins.hpp"
#include "core/shortcuts.hpp"
#include "core/used_last.hpp"
#include "core/wheel.hpp"
#include "core/wheel_rows.hpp"

#include <string>
#include <string_view>

using namespace ol;

namespace {

constexpr uint32_t hold = buttons::r3 | buttons::r1;

/* A menu that has everything a row can be added to. */
class Shortcuts {
  public:
    explicit Shortcuts(const char *settings = "") {
        test::useShortcuts(true);
        test::start(settings);
        test::frame();
        test::car = 0;
    }

    Shortcuts(const Shortcuts &) = delete;
    Shortcuts &operator=(const Shortcuts &) = delete;

    ~Shortcuts() {
        test::frame();
        test::useShortcuts(false);
    }
};

/* Shows the page "Add to" for a row, from the first page. */
void openAddTo(std::initializer_list<const char *> way) {
    if (!isMenuOpen()) {
        test::openMenu();
    }
    size_t left = way.size();
    for (const char *label : way) {
        CHECK(--left == 0 ? test::select(label) : test::choose(label));
    }
    test::press(buttons::triangle);
    test::frame();
}

void goToFirstPage() {
    for (int32_t i = 0; i < 6 && !test::shows(">Main Page<"); i++) {
        test::press(buttons::circle);
        test::frame();
    }
}

bool says(std::string_view text) {
    const char *const notice = currentNotice();
    return notice && std::string_view(notice).find(text) != std::string_view::npos;
}

void pressHotkey(uint32_t button) {
    test::frame(hold);
    test::frame(hold | button);
    test::frame(hold);
    test::frame();
}

} // namespace

/* --- Paths ----------------------------------------------------------------------------------- */

TEST(aRowPathHasNames) {
    const RowPath car = RowPath("garage/fast").with("rocket");
    CHECK_EQUAL(car, RowPath("garage/fast/rocket"));
    CHECK_EQUAL(car.name(), "rocket");
    CHECK_EQUAL(car.parent(), RowPath("garage/fast"));
    CHECK_EQUAL(RowPath("garage").parent(), RowPath());
    CHECK_EQUAL(RowPath().with("garage"), RowPath("garage"));
    CHECK(!RowPath(std::string(250, 'a').c_str()).with("too_long"));
}

TEST(aListOfPathsKeepsItsOrder) {
    char text[32] = {};
    RowPaths paths(text, 4);
    CHECK_EQUAL(paths.size(), 0);
    CHECK(paths.add(RowPath("a")));
    CHECK(paths.add(RowPath("ccc")));
    CHECK(paths.insert(1, RowPath("bb")));
    CHECK(paths.insert(0, RowPath("d")));
    CHECK_EQUAL(text, "d|a|bb|ccc");
    CHECK(paths.isFull());
    CHECK(!paths.add(RowPath("e")));
    CHECK_EQUAL(paths.find(RowPath("bb")), 2);
    CHECK_EQUAL(paths.find(RowPath("b")), RowPaths::none);
    paths.move(0, 3);
    CHECK_EQUAL(text, "a|bb|ccc|d");
    paths.move(2, 0);
    CHECK_EQUAL(text, "ccc|a|bb|d");
    paths.remove(3);
    paths.remove(0);
    CHECK_EQUAL(text, "a|bb");
    CHECK(!paths.add(RowPath(std::string(40, 'x').c_str())));
    paths.remove(5);
    paths.remove(0);
    paths.remove(0);
    CHECK_EQUAL(text, "");
}

/* --- Pins ------------------------------------------------------------------------------------ */

TEST(pinnedRowsComeFirst) {
    static constexpr Item items[] = {Info("A", nullptr), Info("B", nullptr), Info("C", nullptr), Info("D", nullptr)};
    constexpr Page page = {.title = "Page", .items = items};
    const PinnedRows pinned = {.rows = {2, 0}, .count = 2};
    const RowOrder order(page, pinned);
    CHECK_EQUAL(order.size(), 6);
    constexpr int32_t expected[] = {RowOrder::heading, 2, 0, RowOrder::heading, 1, 3};
    for (int32_t place = 0; place < count(expected); place++) {
        CHECK_EQUAL(order.rowAt(place), expected[place]);
        CHECK_EQUAL(order.isHeading(place), expected[place] == RowOrder::heading);
        if (expected[place] != RowOrder::heading) {
            CHECK_EQUAL(order.placeOf(expected[place]), place);
        }
    }
    CHECK_EQUAL(order.positionOf(5), 4);

    const PinnedRows all = {.rows = {3, 2, 1, 0}, .count = 4};
    CHECK_EQUAL(RowOrder(page, all).size(), 5);
}

TEST(aPinnedRowMovesToTheTopOfItsPage) {
    const Shortcuts shortcuts;
    openAddTo({"Garage", "Slow (2)", "Truck"});
    CHECK(test::shows(">Add to: Truck<"));
    CHECK(test::choose("Pin to top of Slow"));
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(">Pinned<"));
    CHECK(test::shows(">Other rows<"));
    CHECK(test::shows(">1/2<")); /* the cursor stays on it */
    test::press(buttons::cross);
    CHECK_EQUAL(test::car, 22U);
    test::press(buttons::padDown);
    test::press(buttons::cross);
    CHECK_EQUAL(test::car, 21U);

    /* The other pages are as they were, and the next time it is the first row. */
    test::press(buttons::circle);
    CHECK(test::choose("Fast (2)"));
    test::frame();
    CHECK(!test::shows(">Pinned<"));
    CHECK(test::game.saved.empty() || test::game.saved.find("pinned_rows") != std::string::npos);
    CHECK_EQUAL(pinnedPaths().at(0), RowPath("garage/slow/truck"));

    test::press(buttons::circle);
    openAddTo({"Slow (2)", "Truck"});
    CHECK(test::choose("Pin to top of Slow"));
    test::press(buttons::circle);
    test::frame();
    CHECK(!test::shows(">Pinned<"));
}

TEST(aRowOfTheFirstPageCanBePinned) {
    const Shortcuts shortcuts("pinned_rows=harbor|garage\n");
    test::openMenu();
    test::frame();
    CHECK(test::shows(">Pinned<"));
    test::press(buttons::cross); /* the menu starts there */
    test::frame();
    CHECK(test::shows(">Harbor<"));
    CHECK(test::shows(">Small (2)<"));
}

/* --- Quick access ---------------------------------------------------------------------------- */

TEST(quickAccessHasRowsFromAnywhere) {
    const Shortcuts shortcuts;
    test::openMenu();
    CHECK(test::choose("Quick access"));
    test::frame();
    CHECK(test::shows(">Triangle on any row adds it here<"));
    goToFirstPage();
    openAddTo({"Inner", "Speed"});
    CHECK(test::choose("Quick access"));
    goToFirstPage();
    openAddTo({"Garage", "Fast (2)", "Comet"});
    CHECK(test::choose("Quick access"));
    goToFirstPage();
    openAddTo({"Garage", "Slow (2)"});
    CHECK(test::choose("Quick access"));
    goToFirstPage();

    CHECK(test::choose("Quick access"));
    const int32_t before = test::speed;
    CHECK(test::select("Speed"));
    test::press(buttons::padRight);
    CHECK_EQUAL(test::speed, before + 1);
    CHECK(test::choose("Comet"));
    CHECK_EQUAL(test::car, 12U);
    CHECK(test::choose("Slow (2)"));
    CHECK(test::choose("Tractor"));
    CHECK_EQUAL(test::car, 21U);
    test::press(buttons::circle);
    test::frame();
    CHECK(test::shows(">Quick access<"));
}

TEST(l3GoesFromQuickAccessToTheOwnPlace) {
    const Shortcuts shortcuts("quick_access=inner/flag|garage/fast/comet|garage/gone\n");
    test::openMenu();
    CHECK(test::choose("Quick access"));
    CHECK(test::select("Flag"));
    test::press(buttons::l3);
    test::frame();
    CHECK(test::shows("Inner Page"));
    CHECK_EQUAL(selectedItem()->label(), "Flag");
    goToFirstPage();

    CHECK(test::choose("Quick access"));
    CHECK(test::select("Gone (not there now)"));
    test::press(buttons::l3);
    test::frame();
    CHECK(test::shows("This row is not there now"));
    CHECK(test::shows(">Quick access<"));
}

TEST(aRowComesOffQuickAccessInTheSamePlace) {
    const Shortcuts shortcuts("quick_access=inner/flag|garage/fast/comet|garage/gone\n");
    openAddTo({"Quick access", "Flag"});
    CHECK(test::shows(">Add to: Flag<"));
    CHECK(test::shows(">Pin to top of Inner Page<"));
    CHECK(test::choose("Quick access"));
    test::press(buttons::circle);
    CHECK_EQUAL(quickAccessPaths().size(), 2);
    CHECK(!test::select("Flag"));

    CHECK(test::select("Gone (not there now)"));
    test::press(buttons::triangle);
    CHECK_EQUAL(quickAccessPaths().size(), 1);
    CHECK(!test::select("Gone (not there now)"));
}

/* The rows of a garage come when it opens, so one that is missing at the start may still be there. */
TEST(rowsThatTheMenuNoLongerHasAreDiscarded) {
    const Shortcuts shortcuts("quick_access=old|inner/old|inner/flag|inner/flag/old|old/flag|garage/old\n"
                              "pinned_rows=inner/old|inner/speed\n"
                              "quick_wheel_rows=inner/old|inner\n"
                              "quick_wheel_rows_3=old/flag\n"
                              "hotkey_r1_l1=inner/old\n"
                              "hotkey_r1_l2=inner/flag\n");
    CHECK_EQUAL(std::string(quickAccessPaths().text()), "inner/flag|garage/old");
    CHECK_EQUAL(std::string(pinnedPaths().text()), "inner/speed");
    CHECK_EQUAL(wheelRows.size(), 1);
    CHECK_EQUAL(wheelRows.on(0).at(0), RowPath("inner"));
    CHECK_EQUAL(usedHotkeys(), buttons::l2);
}

TEST(theFirstRowsOfQuickAccessAreGivenOnce) {
    std::string saved;
    {
        const Shortcuts shortcuts;
        constexpr const char *first[] = {"inner/flag", "garage"};
        startQuickAccessWith(first);
        CHECK_EQUAL(quickAccessPaths().size(), 2);
        quickAccessPaths().remove(0);
        quickAccessPaths().remove(0);
        startQuickAccessWith(first);
        CHECK_EQUAL(quickAccessPaths().size(), 0);
    }
}

TEST(rowsThatChangeCannotBeAdded) {
    const Shortcuts shortcuts;
    test::openMenu();
    CHECK(test::choose("Nearby"));
    test::press(buttons::triangle);
    CHECK(says("The rows here change"));
    test::frame();
    CHECK(test::shows(">Nearby<"));
}

/* --- Hotkeys --------------------------------------------------------------------------------- */

TEST(aHotkeyUsesARow) {
    const Shortcuts shortcuts;
    openAddTo({"Inner", "Flag"});
    CHECK(test::choose("Hotkey"));
    test::frame();
    CHECK(test::shows(">Hotkey: Flag<"));
    CHECK(test::choose("D-pad Left"));
    CHECK(says("Now on R3 + R1 + D-pad Left"));
    test::frame();
    CHECK(test::shows(">R3 + R1 + D-pad Left<")); /* back on the page before */
    test::press(test::openCombo);
    CHECK(!isMenuOpen());

    CHECK(test::flag);
    pressHotkey(buttons::padLeft);
    CHECK(!test::flag);
    CHECK_EQUAL(test::game.message, "Flag: Off");

    /* In the other order, and with one of them missing. */
    test::frame(buttons::r1);
    test::frame(hold);
    CHECK_EQUAL(test::frame(hold | buttons::padLeft) & buttons::padLeft, buttons::padLeft); /* not for the game */
    CHECK(test::flag);
    test::frame();
    test::frame(buttons::r1);
    CHECK_EQUAL(test::frame(buttons::r1 | buttons::padLeft), 0U);
    CHECK(test::flag);
    test::frame();
}

TEST(aHotkeySwitchesSeveralTogether) {
    const Shortcuts shortcuts;
    test::frontDoor = false;
    test::rearDoor = true;
    openAddTo({"Doors", "Both"});
    CHECK(test::choose("Hotkey"));
    test::frame();
    CHECK(test::choose("D-pad Left"));
    test::frame();
    test::press(test::openCombo);
    pressHotkey(buttons::padLeft);
    CHECK(test::frontDoor && test::rearDoor);
    CHECK_EQUAL(test::game.message, "Both: On");
    pressHotkey(buttons::padLeft);
    CHECK(!test::frontDoor && !test::rearDoor);
    CHECK_EQUAL(test::game.message, "Both: Off");
}

TEST(aHotkeyHoldKeepsTheMenuAndTheWheelClosed) {
    const Shortcuts shortcuts("quick_wheel_rows=inner/flag\n");
    pressHotkey(buttons::padRight);
    CHECK(!isMenuOpen());
    pressHotkey(buttons::padLeft);
    CHECK(!isQuickWheelOpen());
    CHECK(test::flag);
    test::press(test::openCombo);
    CHECK(isMenuOpen());
}

TEST(aHotkeyOpensAPageAndACar) {
    const Shortcuts shortcuts("hotkey_r1_right=garage/slow\nhotkey_r1_l1=harbor/small/canoe\n");
    pressHotkey(buttons::l1);
    CHECK_EQUAL(test::car, 1031U);
    pressHotkey(buttons::padRight);
    CHECK(isMenuOpen());
    test::frame();
    CHECK(test::shows(">Slow<"));
    test::press(buttons::cross);
    CHECK_EQUAL(test::car, 21U);

    /* A page of the menu still has its own rows after a hotkey used others. */
    test::press(test::openCombo);
    pressHotkey(buttons::l1);
    test::press(test::openCombo);
    test::press(buttons::cross);
    CHECK_EQUAL(test::car, 21U);
}

TEST(aUsedHotkeyAsksFirst) {
    const Shortcuts shortcuts("hotkey_r1_up=garage/fast/comet\n");
    openAddTo({"Inner", "Flag"});
    CHECK(test::choose("Hotkey"));
    CHECK(test::choose("D-pad Up"));
    test::frame();
    CHECK(test::shows(">Replace this hotkey?<"));
    CHECK(test::shows(">R3 + R1 + D-pad Up uses Comet now.<"));
    CHECK(test::choose("No"));
    CHECK_EQUAL(hotkeyPath(0), RowPath("garage/fast/comet"));
    CHECK(test::choose("D-pad Up"));
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(hotkeyPath(0), RowPath("inner/flag"));
    CHECK(test::shows(">Add to: Flag<"));

    /* It has one button at most. */
    CHECK(test::choose("Hotkey"));
    CHECK(test::choose("L2"));
    CHECK(!hotkeyPath(0));
    CHECK_EQUAL(findHotkey(RowPath("inner/flag")), 5);
    goToFirstPage();

    CHECK(test::choose("Hotkeys"));
    CHECK(test::choose("L2"));
    test::frame();
    CHECK(test::shows(">Take this hotkey off?<"));
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(findHotkey(RowPath("inner/flag")), -1);
}

TEST(aPageKeepsItsRowsWhileHotkeysAreChosen) {
    const Shortcuts shortcuts("hotkey_r1_up=harbor/small/canoe\n");
    openAddTo({"Garage", "Slow (2)", "Truck"});
    CHECK(test::choose("Hotkey"));
    test::press(buttons::circle);
    test::press(buttons::circle);
    test::press(buttons::cross);
    CHECK_EQUAL(test::car, 22U);
}

TEST(aSliderFitsQuickAccessOnly) {
    const Shortcuts shortcuts;
    openAddTo({"Inner", "Speed"});
    CHECK(test::choose("Hotkey"));
    test::frame();
    CHECK(test::shows(">Add to: Speed<"));
    CHECK(test::shows(">Not for a number<"));
}

/* --- Rows for what is chosen ------------------------------------------------------------------ */

namespace {

/* Two slots with names, of which the first one is chosen. */
class Slots : public Shortcuts {
  public:
    explicit Slots(const char *settings = "") : Shortcuts(settings) {
        test::slot = 1;
        test::slotNames[0] = "Blue";
        test::slotNames[1] = "Red";
        test::usedSlot = 0;
    }
};

const RowPath blueSlot("slots/all_slots/slot_1");

} // namespace

TEST(aRowForAChosenSlotStaysWithThatSlot) {
    const Slots slots;
    openAddTo({"Slots", "Use the slot"});
    CHECK(test::shows(">Add to: Blue<"));
    CHECK(test::choose("Quick access"));
    CHECK(test::choose("Pin to top of All slots"));
    CHECK(test::choose("Hotkey"));
    CHECK(test::choose("Square"));
    CHECK(test::choose("Quick wheel"));
    test::press(buttons::cross);
    CHECK_EQUAL(quickAccessPaths().at(0), blueSlot);
    CHECK_EQUAL(pinnedPaths().at(0), blueSlot);
    CHECK(findHotkey(blueSlot) >= 0);
    CHECK_EQUAL(wheelRows.on(0).at(0), blueSlot);
    goToFirstPage();
    test::press(test::openCombo);

    test::slot = 2; /* whatever is chosen later */
    pressHotkey(buttons::square);
    CHECK_EQUAL(test::usedSlot, 1);
    test::usedSlot = 0;
    test::frame(buttons::r3);
    test::frame(buttons::r3 | buttons::padLeft);
    CHECK(test::shows(">Blue<"));
    test::frame(buttons::padLeft, {.x = 0, .y = -128});
    test::frame();
    CHECK_EQUAL(test::usedSlot, 1);
    test::usedSlot = 0;
    test::openMenu();
    CHECK(test::choose("Quick access"));
    CHECK(test::choose("Blue"));
    CHECK_EQUAL(test::usedSlot, 1);
    goToFirstPage();
    CHECK(test::choose("Slots"));
    CHECK(test::choose("Use the slot"));
    CHECK_EQUAL(test::usedSlot, 2);
}

TEST(aRowElsewhereFollowsTheNameOfItsSlot) {
    const Slots slots("quick_access=slots/all_slots/slot_1\nquick_wheel_rows=slots/all_slots/slot_1\n"
                      "hotkey_r1_up=slots/all_slots/slot_1\n");
    const auto open = [] {
        test::frame(buttons::r3);
        test::frame(buttons::r3 | buttons::padLeft);
    };
    open();
    CHECK(test::shows(">Blue<"));
    test::frame(buttons::padLeft | buttons::circle);
    test::frame();
    test::slotNames[0] = "Green";
    open();
    CHECK(test::shows(">Green<"));
    CHECK(!test::shows(">Blue<"));
    test::frame(buttons::padLeft | buttons::circle);
    test::frame();
    for (const char *name : {"Pink", "Grey"}) {
        test::slotNames[0] = name;
        for (const char *page : {"Quick access", "Hotkeys"}) {
            test::openMenu();
            goToFirstPage();
            CHECK(test::choose(page));
            test::frame();
            CHECK(test::shows(name));
            goToFirstPage();
            test::press(test::openCombo);
        }
    }
}

/* --- What is on now, and what was used last -------------------------------------------------- */

namespace {

const Page &pageCalled(std::string_view label) {
    for (const Item &item : menuDefinition.firstPage.items) {
        if (item.label() == label) {
            return item.page();
        }
    }
    return menuDefinition.firstPage;
}

/* Rows for the menu to say that they are on. */
void addFlag(AddActiveRow add) {
    const Page &inner = pageCalled("Inner");
    if (test::flag) {
        add(inner, inner.items[0]);
    }
}

void addSpeedAndFlag(AddActiveRow add) {
    const Page &inner = pageCalled("Inner");
    if (test::speed != 0) {
        add(inner, inner.items[1]);
    }
    addFlag(add);
    addFlag(add);
}

/* A page without a room for its rows is the same as people nearby. */
void addFlagOfNearby(AddActiveRow add) {
    const Page &nearby = pageCalled("Nearby");
    add(nearby, nearby.items[0]);
}

std::string usedLast() {
    return usedPaths().text();
}

void openQuickAccess() {
    if (!isMenuOpen()) {
        test::openMenu();
    }
    goToFirstPage();
    CHECK(test::choose("Quick access"));
    test::frame();
}

/* The labels on quick access, one after the other. */
std::string rowsOfQuickAccess() {
    std::string labels;
    for (const Item &item : quickAccessPage.items) {
        labels += (labels.empty() ? "" : ", ") + std::string(item.label());
    }
    return labels;
}

} // namespace

TEST(quickAccessListsWhatIsOnAndWhatWasUsedLast) {
    const Shortcuts shortcuts("flag=1\nquick_access=garage\nused_last=garage/fast/comet|inner/speed\n");
    showActiveRows(addFlag);
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "Garage, On now, Flag, Used last, Comet, Speed");
    CHECK(test::shows(">1/4<"));
    CHECK(test::choose("Comet"));
    CHECK_EQUAL(test::car, 12U);
    const int32_t before = test::speed;
    CHECK(test::select("Speed"));
    test::press(buttons::padLeft);
    CHECK_EQUAL(test::speed, before - 1);
}

TEST(aListWithoutRowsHasNoHeading) {
    const Shortcuts shortcuts("flag=0\n");
    showActiveRows(addFlag);
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "Triangle on any row adds it here");
    test::flag = true;
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "On now, Flag");
    CHECK(test::shows(">1/1<"));
}

TEST(aSwitchStaysOnTheListUntilThePageIsOpenedAgain) {
    const Shortcuts shortcuts("flag=1\nspeed=2\nquick_access=garage\nused_last=garage/fast/comet\n");
    showActiveRows(addSpeedAndFlag);
    openQuickAccess();
    const std::string before = "Garage, On now, Speed, Flag, Used last, Comet";
    CHECK_EQUAL(rowsOfQuickAccess(), before);
    CHECK(test::choose("Flag"));
    CHECK(!test::flag);
    CHECK_EQUAL(usedLast(), "inner/flag|garage/fast/comet");
    CHECK_EQUAL(rowsOfQuickAccess(), before);
    test::press(buttons::triangle); /* goes to another page and back */
    test::frame();
    CHECK(test::shows(">Add to: Flag<"));
    test::press(buttons::circle);
    test::frame();
    CHECK_EQUAL(rowsOfQuickAccess(), before);
    CHECK_EQUAL(std::string(selectedItem()->label()), "Flag");

    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "Garage, On now, Speed, Used last, Flag, Comet");
}

/* Otherwise Cross would use another row than the last time. */
TEST(theCursorStaysOnItsRowWhenTheListsChange) {
    const Shortcuts shortcuts("flag=1\nused_last=garage/fast/rocket|garage/fast/comet\n");
    showActiveRows(addFlag);
    openQuickAccess();
    CHECK(test::choose("Comet"));
    test::press(test::openCombo);
    test::openMenu();
    test::frame();
    CHECK_EQUAL(rowsOfQuickAccess(), "On now, Flag, Used last, Comet, Rocket");
    CHECK_EQUAL(std::string(selectedItem()->label()), "Comet");

    /* One that left its list is in the other one now. */
    CHECK(test::choose("Flag"));
    test::press(test::openCombo);
    test::openMenu();
    test::frame();
    CHECK_EQUAL(rowsOfQuickAccess(), "Used last, Flag, Comet, Rocket");
    CHECK_EQUAL(std::string(selectedItem()->label()), "Flag");

    /* A row more on the list of the player moves the others down. */
    CHECK(test::select("Rocket"));
    test::press(buttons::triangle);
    CHECK(test::choose("Quick access"));
    test::press(buttons::circle);
    test::frame();
    CHECK_EQUAL(rowsOfQuickAccess(), "Rocket, Used last, Flag, Comet, Rocket");
    CHECK(test::shows(">4/4<"));
}

TEST(rowsThatChangeCanBeSwitchedOffButNotKept) {
    const Shortcuts shortcuts("flag=1\n");
    showActiveRows(addFlagOfNearby);
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "On now, Flag");
    test::press(buttons::triangle);
    CHECK(says("The rows here change"));
    CHECK(test::choose("Flag"));
    CHECK(!test::flag);
    CHECK_EQUAL(usedLast(), "");

    CHECK((goToFirstPage(), test::choose("Nearby")));
    CHECK(test::choose("Flag"));
    CHECK_EQUAL(usedLast(), "");
}

TEST(actionsAndSwitchesAreUsedAtOnce) {
    const Shortcuts shortcuts;
    test::openMenu();
    CHECK(test::choose("Garage"));
    CHECK(test::choose("Slow (2)"));
    CHECK_EQUAL(usedLast(), ""); /* a page that was only opened */
    CHECK(test::choose("Truck"));
    CHECK(test::choose("Tractor"));
    CHECK(test::choose("Truck"));
    goToFirstPage();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Flag"));
    test::press(buttons::padRight);
    CHECK_EQUAL(usedLast(), "inner/flag|garage/slow/truck|garage/slow/tractor");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("used_last=inner/flag|garage/slow/truck|garage/slow/tractor\n") != std::string::npos);
}

TEST(aNumberIsUsedWhenThePlayerLeavesItsRow) {
    const Shortcuts shortcuts("speed=3\n");
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Speed"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK_EQUAL(usedLast(), "");
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    test::press(buttons::padUp);
    CHECK_EQUAL(usedLast(), ""); /* it is what it was before */

    CHECK(test::select("Speed"));
    test::press(buttons::padRight);
    test::press(buttons::padUp);
    CHECK_EQUAL(usedLast(), "inner/speed");

    CHECK(test::choose("Flag"));
    CHECK(test::select("Speed"));
    test::press(buttons::padRight);
    CHECK_EQUAL(usedLast(), "inner/flag|inner/speed");
    test::press(test::openCombo);
    CHECK(test::game.saved.find("used_last=inner/speed|inner/flag\n") != std::string::npos);
}

TEST(anActionThatAsksFirstIsUsedAfterYes) {
    const Shortcuts shortcuts("hotkey_r1_l1=files/delete_the_files\n");
    test::files = 2;
    pressHotkey(buttons::l1);
    CHECK(test::choose("No"));
    CHECK_EQUAL(usedLast(), "");
    pressHotkey(buttons::l1);
    CHECK(test::choose("Yes"));
    CHECK_EQUAL(usedLast(), "files/delete_the_files");
}

TEST(aTypedNumberIsUsed) {
    const Shortcuts shortcuts("speed=3\n");
    fake::Keyboard::use();
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::choose("Speed"));
    fake::Keyboard::confirm("3");
    CHECK_EQUAL(usedLast(), "");
    CHECK(test::choose("Speed"));
    fake::Keyboard::confirm("7");
    CHECK_EQUAL(test::speed, 7);
    CHECK_EQUAL(usedLast(), "inner/speed");
}

TEST(hotkeysTheWheelAndASearchCountAsUsed) {
    const Shortcuts shortcuts("hotkey_r1_l1=harbor/small/canoe\nhotkey_r1_l2=garage\nquick_wheel_rows=inner/flag\n");
    pressHotkey(buttons::l1);
    CHECK_EQUAL(usedLast(), "harbor/small/canoe");
    test::frame(buttons::r3);
    test::frame(buttons::r3 | buttons::padLeft);
    test::frame(buttons::padLeft, {.x = 0, .y = -128});
    test::frame();
    CHECK_EQUAL(usedLast(), "inner/flag|harbor/small/canoe");
    pressHotkey(buttons::l2);
    CHECK(isMenuOpen());
    CHECK_EQUAL(usedLast(), "inner/flag|harbor/small/canoe");

    fake::Keyboard::use();
    goToFirstPage();
    test::press(buttons::r3);
    fake::Keyboard::confirm("tractor");
    test::press(buttons::cross);
    CHECK_EQUAL(test::car, 21U);
    CHECK_EQUAL(usedLast(), "garage/slow/tractor|inner/flag|harbor/small/canoe");
}

TEST(theSettingsOfShortcutsAreNotUsedRows) {
    const Shortcuts shortcuts("hotkey_r1_up=garage/fast/comet\n");
    openAddTo({"Inner", "Flag"});
    CHECK(test::choose("Quick access"));
    CHECK(test::choose("Hotkey"));
    CHECK(test::choose("Square"));
    goToFirstPage();
    CHECK(test::choose("Hotkeys"));
    CHECK(test::choose("D-pad Up"));
    CHECK(test::choose("Yes"));
    CHECK(!hotkeyPath(0));
    goToFirstPage();
    CHECK(test::choose("Wheel"));
    CHECK(test::select("Hold to open"));
    test::press(buttons::padRight);
    goToFirstPage();
    CHECK_EQUAL(usedLast(), "");
}

TEST(onlyTheLastEightAreKept) {
    const Shortcuts shortcuts("used_last=a|b|c|garage/x3|garage/x4|garage/x5|garage/x6|garage/x7\n");
    CHECK_EQUAL(usedPaths().size(), 5); /* the others are not in the menu */
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "Triangle on any row adds it here"); /* the garage does not have them */
    for (const char *path : {"y1", "y2", "y3", "y4", "x7"}) {
        usedPaths().remove(usedPaths().find(RowPath("garage").with(path)));
        noteUse(RowPath("garage").with(path));
    }
    CHECK_EQUAL(usedLast(), "garage/x7|garage/y4|garage/y3|garage/y2|garage/y1|garage/x3|garage/x4|garage/x5");
}

TEST(aUsedRowForAChosenSlotStaysWithThatSlot) {
    const Slots slots;
    test::openMenu();
    CHECK(test::choose("Slots"));
    CHECK(test::choose("Use the slot"));
    CHECK_EQUAL(usedLast(), blueSlot.text);
    test::slot = 2;
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "Used last, Blue");
    test::usedSlot = 0;
    CHECK(test::choose("Blue"));
    CHECK_EQUAL(test::usedSlot, 1);
}

TEST(aSearchFromQuickAccessFindsARowOnce) {
    const Shortcuts shortcuts("flag=1\nquick_access=inner/flag\nused_last=inner/flag\n");
    showActiveRows(addFlag);
    fake::Keyboard::use();
    openQuickAccess();
    CHECK_EQUAL(rowsOfQuickAccess(), "Flag, On now, Flag, Used last, Flag");
    test::press(buttons::r3);
    fake::Keyboard::confirm("flag");
    CHECK(test::shows(">Inner Page<"));
    CHECK(test::shows(">1/1<"));
    test::press(buttons::cross);
    CHECK(!test::flag);
}

TEST(whatWasUsedLastIsAddedFromItsOwnPlace) {
    const Shortcuts menu;
    test::openMenu();
    CHECK(test::choose("Harbor"));
    CHECK(!test::shows(">Last used<"));
    CHECK(test::choose("Small (2)"));
    CHECK(test::choose("Canoe"));
    CHECK_EQUAL(test::car, 1031U);
    test::press(buttons::circle);
    CHECK(test::shows(">Last used<"));
    CHECK(test::select("Small (2)")); /* the cursor stays on the group */
    CHECK(test::choose("Canoe"));

    test::press(buttons::triangle);
    test::frame();
    CHECK(test::choose("Quick access"));
    CHECK_EQUAL(quickAccessPaths().at(0), RowPath("harbor/small/canoe"));

    goToFirstPage();
    test::press(test::openCombo);
    CHECK(test::game.saved.find("last_boats=00000000000v\n") != std::string::npos);
}
