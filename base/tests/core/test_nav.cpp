#include "check.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/nav.hpp"

#include <cmath>

using namespace ol;

namespace {

bool toggle;
int32_t number;
int32_t choice;
int32_t actions;
int32_t changes;

void act() {
    actions++;
}

void change() {
    changes++;
}

const char *const options[] = {"A", "B", "C", nullptr};
constexpr IntRange range = {.min = 0, .max = 3, .step = 1, .initial = 0};

constexpr Item innerItems[] = {
    Action("Run", act),
    Action("Run again", act),
};
constexpr Page innerPage = {.title = "Inner", .items = innerItems};

constexpr Item rootItems[] = {
    Toggle("Toggle", toggle).onChange(change),
    Number("Number", number, range, "%").onChange(change),
    Choice("Choice", choice, options).onChange(change),
    Submenu("Inner", innerPage),
};
constexpr Page rootPage = {.title = "Root", .items = rootItems};

/* Both characters share a page. */
constexpr Item statsItems[] = {
    Submenu("First character", innerPage),
    Submenu("Second character", innerPage),
};
constexpr Page statsPage = {.title = "Stats", .items = statsItems};

constexpr Item nestedItems[] = {
    Submenu("Self", innerPage),
    Submenu("Stats", statsPage),
};
constexpr Page nestedPage = {.title = "Nested", .items = nestedItems};

constexpr Item longItems[] = {
    Info("0", nullptr), Info("1", nullptr), Info("2", nullptr), Info("3", nullptr), Info("4", nullptr),
    Info("5", nullptr), Info("6", nullptr), Info("7", nullptr), Info("8", nullptr), Info("9", nullptr),
};
constexpr Page longPage = {.title = "Long", .items = longItems};

constexpr Item sectionItems[] = {
    Section("First"), Info("0", nullptr), Info("1", nullptr), Section("Second"), Info("2", nullptr), Info("3", nullptr),
};
constexpr Page sectionPage = {.title = "Sections", .items = sectionItems};

constexpr Item notedItems[] = {
    Submenu("One", innerPage), Note("A line"),     Note("Another line"),   Submenu("Two", innerPage),
    Note("A third line"),      Section("The end"), Info("Three", nullptr), Note("The last line"),
};
constexpr Page notedPage = {.title = "Notes", .items = notedItems};

/* An open menu, with a controller to move through it. */
class Menu {
  public:
    explicit Menu(const Page &page, int32_t visibleRows = 4) : navigation(page, visibleRows, test::openCombo) {
        toggle = false;
        number = 0;
        choice = 0;
        actions = 0;
        changes = 0;
        tap(test::openCombo);
    }

    NavigationEvents step(uint32_t held, uint32_t pressed = 0) {
        input_ = nextInput(input_, held, pressed, {}, {});
        return navigation.update(input_);
    }

    void hold(uint32_t button, int32_t frames, float seconds = Navigation::usualFrame) {
        for (int32_t i = 0; i < frames; i++) {
            input_ = nextInput(input_, button, 0, {}, {});
            navigation.update(input_, seconds);
        }
    }

    NavigationEvents tap(uint32_t button, int32_t times = 1) {
        NavigationEvents events;
        for (int32_t i = 0; i < times; i++) {
            events = step(button, button);
            step(0);
        }
        return events;
    }

    [[nodiscard]] int32_t cursor() const { return navigation.top().cursor; }
    [[nodiscard]] int32_t scroll() const { return navigation.top().scroll; }

    Navigation navigation;

  private:
    Input input_;
};

bool isNear(float value, float expected, float room) {
    return std::abs(value - expected) <= room;
}

std::string valueOf(const Item &item) {
    char text[32];
    TextWriter out(text);
    writeItemValue(item, out);
    return text;
}

} // namespace

TEST(aNumberCanShowAWordInstead) {
    static constexpr Item item = Number("Limit", number, range, " km/h").shows([](TextWriter &out, const Item &shown) {
        if (*shown.number().value == 0) {
            out.append("Off");
        } else {
            out.append(*shown.number().value, shown.number().unit);
        }
    });
    number = 0;
    CHECK_EQUAL(valueOf(item), "Off");
    number = 2;
    CHECK_EQUAL(valueOf(item), "2 km/h");
}

TEST(aClosedMenuDoesNotMove) {
    Menu menu(rootPage);
    CHECK(menu.navigation.isOpen());
    CHECK(menu.tap(test::openCombo).closed);
    CHECK(!menu.navigation.isOpen());
    CHECK(!menu.tap(buttons::padDown).moved);
    CHECK_EQUAL(menu.cursor(), 0);
    CHECK(menu.tap(test::openCombo).opened);
}

TEST(changesValues) {
    Menu menu(rootPage);
    CHECK(menu.tap(buttons::cross).changed);
    CHECK(toggle);
    CHECK_EQUAL(changes, 1);

    menu.tap(buttons::padDown);
    menu.tap(buttons::padRight, 5);
    CHECK_EQUAL(number, 3);
    CHECK_EQUAL(changes, 4);
    menu.tap(buttons::padLeft);
    CHECK_EQUAL(number, 2);

    menu.tap(buttons::padDown);
    menu.tap(buttons::padLeft);
    CHECK_EQUAL(choice, 2);
    menu.tap(buttons::cross);
    CHECK_EQUAL(choice, 0);
}

TEST(aGroupTurnsItsSwitchesOnAndOffTogether) {
    static bool first;
    static bool second;
    static constexpr bool *const both[] = {&first, &second};
    static constexpr Item items[] = {ToggleGroup("Both", both).onChange(change)};
    static constexpr Page page = {.title = "Group", .items = items};
    const Item &group = items[0];
    for (const uint32_t button : {buttons::cross, buttons::padRight, buttons::padLeft}) {
        first = false;
        second = false;
        Menu menu(page);
        CHECK_EQUAL(group.switchState(), SwitchState::Off);
        CHECK(menu.tap(button).isSwitch);
        CHECK(first && second);
        CHECK_EQUAL(group.switchState(), SwitchState::On);
        menu.tap(button);
        CHECK(!first && !second);

        second = true;
        CHECK_EQUAL(group.switchState(), SwitchState::Partial);
        menu.tap(button);
        CHECK(first && second);
        CHECK_EQUAL(changes, 3);
    }
}

TEST(squareGivesEachSwitchOfAGroupItsNormalValue) {
    static constexpr bool *const both[] = {&test::flag, &toggle};
    static constexpr Item items[] = {ToggleGroup("Both", both), ToggleGroup("Not saved", {&both[1], 1})};
    static constexpr Page page = {.title = "Group", .items = items};
    Menu menu(page);
    test::flag = false;
    toggle = true;
    CHECK(menu.tap(buttons::square).changed);
    CHECK(test::flag);
    CHECK(toggle); /* it is in no settings */
    menu.tap(buttons::padDown);
    CHECK(!menu.navigation.canReset());
}

TEST(squareGivesASettingItsNormalValue) {
    static constexpr IntRange speeds = {.min = 0, .max = 10, .step = 1, .initial = 0};
    static constexpr Item items[] = {
        Number("Speed", test::speed, speeds).onChange(change),
        Choice("Color", test::color, options).onChange(change),
        Number("Not a setting", number, range).onChange(change),
        Toggle("Flag", test::flag),
    };
    static constexpr Page page = {.title = "Reset", .items = items};
    Menu menu(page);
    test::speed = 9;
    test::color = 2;
    number = 2;
    CHECK((menu.navigation.usedButtons() & buttons::square) != 0);
    CHECK(menu.tap(buttons::square).changed);
    CHECK_EQUAL(test::speed, 3);
    CHECK_EQUAL(changes, 1);

    menu.tap(buttons::padDown);
    menu.tap(buttons::square);
    CHECK_EQUAL(test::color, 1);

    menu.tap(buttons::padDown);
    CHECK(!menu.navigation.canReset());
    CHECK((menu.navigation.usedButtons() & buttons::square) == 0);
    CHECK(!menu.tap(buttons::square).changed);
    CHECK_EQUAL(number, 2);

    menu.tap(buttons::padDown);
    CHECK(!menu.navigation.canReset());
    menu.navigation.close();
    CHECK(!menu.navigation.canReset());
}

TEST(goesToASubmenuAndBack) {
    Menu menu(rootPage);
    menu.tap(buttons::padUp);
    CHECK_EQUAL(menu.cursor(), 3);
    CHECK(menu.tap(buttons::cross).moved);
    CHECK(menu.navigation.top().page == &innerPage);

    CHECK(menu.tap(buttons::cross).acted);
    CHECK_EQUAL(actions, 1);

    CHECK(menu.tap(buttons::circle).moved);
    CHECK(menu.navigation.top().page == &rootPage);
    CHECK_EQUAL(menu.cursor(), 3);

    CHECK(menu.tap(buttons::circle).closed);
    CHECK(!menu.navigation.isOpen());
}

/* To the second item of the second character. */
void goDeep(Menu &menu) {
    for (int32_t i = 0; i < 2; i++) {
        menu.tap(buttons::padDown);
        menu.tap(buttons::cross);
    }
    menu.tap(buttons::padDown);
}

TEST(remembersThePlaceInSubmenus) {
    Menu menu(nestedPage);
    goDeep(menu);
    CHECK(menu.tap(buttons::circle, 3).closed);

    menu.tap(test::openCombo);
    CHECK_EQUAL(menu.cursor(), 1);
    menu.tap(buttons::cross);
    CHECK(menu.navigation.top().page == &statsPage);
    CHECK_EQUAL(menu.cursor(), 1);
    menu.tap(buttons::cross);
    CHECK(menu.navigation.top().page == &innerPage);
    CHECK_EQUAL(menu.cursor(), 1);
}

TEST(anotherSubmenuForgetsThePlace) {
    Menu menu(nestedPage);
    goDeep(menu);
    menu.tap(buttons::circle, 2);
    menu.tap(buttons::padUp);
    menu.tap(buttons::cross);
    CHECK(menu.navigation.top().page == &innerPage);
    CHECK_EQUAL(menu.cursor(), 0);

    menu.tap(buttons::circle);
    menu.tap(buttons::padDown);
    menu.tap(buttons::cross);
    CHECK(menu.navigation.top().page == &statsPage);
    CHECK_EQUAL(menu.cursor(), 0);
}

TEST(aSharedPageStartsAgainFromAnotherRow) {
    Menu menu(nestedPage);
    goDeep(menu);
    menu.tap(buttons::circle);
    menu.tap(buttons::padUp);
    menu.tap(buttons::cross);
    CHECK(menu.navigation.top().page == &innerPage);
    CHECK_EQUAL(menu.cursor(), 0);
}

TEST(theComboClosesWithoutSideEffects) {
    Menu menu(rootPage);
    menu.tap(buttons::padDown);
    menu.step(buttons::r3, buttons::r3);
    CHECK(menu.step(test::openCombo, buttons::padRight).closed);
    CHECK_EQUAL(number, 0);
    CHECK_EQUAL(changes, 0);
}

TEST(aHeldDirectionRepeats) {
    Menu menu(longPage);
    menu.step(buttons::padDown, buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 1);
    menu.hold(buttons::padDown, 5); /* no longer than somebody presses it */
    CHECK_EQUAL(menu.cursor(), 1);
    menu.hold(buttons::padDown, 6);
    CHECK_EQUAL(menu.cursor(), 5);
}

TEST(aDirectionThatIsHeldLongerGoesFaster) {
    static Item items[300];
    static Page page = {.title = "Hundreds"};
    items[0] = Section("Heading");
    for (int32_t i = 1; i < 300; i++) {
        items[i] = Info("Row", nullptr);
    }
    page.items = items;
    Menu menu(page);
    const auto rowsInASecond = [&menu](int32_t frames) {
        const int32_t before = menu.cursor();
        menu.hold(buttons::padDown, frames);
        return static_cast<float>(menu.cursor() - before) * 30.0F / static_cast<float>(frames);
    };
    menu.step(buttons::padDown, buttons::padDown);
    menu.hold(buttons::padDown, 16);
    CHECK(isNear(rowsInASecond(30), 45.0F, 1.0F));
    menu.hold(buttons::padDown, 15);
    CHECK(isNear(rowsInASecond(30), 90.0F, 1.0F));

    /* It stops at both ends, and the next press goes on at the other one. */
    menu.hold(buttons::padDown, 100);
    CHECK_EQUAL(menu.cursor(), 299);
    menu.step(0);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 1);
    menu.tap(buttons::padDown, 40);
    menu.step(buttons::padUp, buttons::padUp);
    menu.hold(buttons::padUp, 200);
    CHECK_EQUAL(menu.cursor(), 1);
}

TEST(aHeldDirectionIsAsFastAtAnyFrameRate) {
    static Item items[300];
    static Page page = {.title = "Hundreds"};
    for (Item &item : items) {
        item = Info("Row", nullptr);
    }
    page.items = items;
    const auto rowsAfterASecond = [](int32_t rate) {
        Menu menu(page);
        menu.step(buttons::padDown, buttons::padDown);
        menu.hold(buttons::padDown, rate, 1.0F / static_cast<float>(rate));
        return static_cast<float>(menu.cursor());
    };
    CHECK(isNear(rowsAfterASecond(30), rowsAfterASecond(60), 2.0F));
    CHECK(isNear(rowsAfterASecond(60), rowsAfterASecond(120), 2.0F));
}

TEST(aLongRangeGoesFasterThanAShortOne) {
    static constexpr IntRange wide = {.min = 0, .max = 1000, .step = 1, .initial = 0};
    static constexpr IntRange narrow = {.min = 0, .max = 20, .step = 1, .initial = 0};
    static constexpr Item items[] = {Number("Wide", number, wide), Number("Narrow", number, narrow)};
    static constexpr Page page = {.title = "Numbers", .items = items};
    Menu menu(page);
    menu.step(buttons::padRight, buttons::padRight);
    menu.hold(buttons::padRight, 30);
    const int32_t far = number;
    number = 0;
    menu.step(0);
    menu.tap(buttons::padDown);
    menu.step(buttons::padRight, buttons::padRight);
    menu.hold(buttons::padRight, 30);
    CHECK(far > 25);
    CHECK(number > 5 && number < 10);
}

TEST(aHeldSwitchChangesOnce) {
    Menu menu(rootPage);
    menu.step(buttons::padRight, buttons::padRight);
    menu.hold(buttons::padRight, 100);
    CHECK(toggle);
    CHECK_EQUAL(changes, 1);
}

TEST(aValueSaysOnceThatItIsAtItsEnd) {
    Menu menu(rootPage);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.tap(buttons::padLeft).stoppedAt, -1);
    CHECK_EQUAL(menu.tap(buttons::padLeft).stoppedAt, -1);
    CHECK_EQUAL(menu.tap(buttons::padRight).stoppedAt, 0);
    int32_t stops = 0;
    menu.step(buttons::padRight, buttons::padRight);
    for (int32_t i = 0; i < 100; i++) {
        stops += menu.step(buttons::padRight).stoppedAt;
    }
    CHECK_EQUAL(number, 3);
    CHECK_EQUAL(stops, 1);
}

TEST(theViewFollowsTheCursor) {
    Menu menu(longPage);
    menu.tap(buttons::padDown, 5);
    CHECK_EQUAL(menu.cursor(), 5);
    CHECK_EQUAL(menu.scroll(), 2);
    menu.tap(buttons::padUp, 5);
    CHECK_EQUAL(menu.scroll(), 0);
    menu.tap(buttons::padUp);
    CHECK_EQUAL(menu.cursor(), 9);
    CHECK_EQUAL(menu.scroll(), 6);

    menu.navigation.setVisibleRows({.usual = 20, .besideCategories = 20, .inWindow = 20});
    menu.tap(buttons::padUp);
    CHECK_EQUAL(menu.scroll(), 0);
}

TEST(theCursorSkipsHeadings) {
    Menu menu(sectionPage, 3);
    CHECK_EQUAL(menu.cursor(), 1);
    menu.tap(buttons::padDown, 2);
    CHECK_EQUAL(menu.cursor(), 4);
    CHECK_EQUAL(RowOrder(sectionPage, {}).positionOf(4), 3);
    CHECK_EQUAL(RowOrder(sectionPage, {}).positionOf(5), 4);
    menu.tap(buttons::padDown, 2);
    CHECK_EQUAL(menu.cursor(), 1);
    CHECK_EQUAL(menu.scroll(), 0); /* its heading is in view again */
    menu.tap(buttons::padUp);
    CHECK_EQUAL(menu.cursor(), 5);
}

TEST(theCursorSkipsNotesAndShowsThoseOfItsRow) {
    Menu menu(notedPage, 3);
    CHECK_EQUAL(menu.cursor(), 0);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 3);
    CHECK_EQUAL(menu.scroll(), 2); /* down to the third line */
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 6);
    CHECK_EQUAL(menu.scroll(), 5); /* from the heading to the last line */
    CHECK_EQUAL(RowOrder(notedPage, {}).positionOf(7), 3);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 0);
    CHECK_EQUAL(menu.scroll(), 0);
}

TEST(aRowStaysInSightWithMoreNotesThanThereIsRoomFor) {
    Menu menu(notedPage, 2);
    CHECK_EQUAL(menu.cursor(), 0);
    CHECK_EQUAL(menu.scroll(), 0);
}

TEST(aRowOfItsOwnCanBeHiddenToo) {
    static constexpr Item items[] = {
        Action("Run", act),
        Action("Last", act).shownWhile([] { return number == 3; }),
    };
    static constexpr Page page = {.title = "Ways", .items = items};
    const PinnedRows none;
    number = 0;
    CHECK_EQUAL(RowOrder(page, none).size(), 1);
    number = 3;
    CHECK_EQUAL(RowOrder(page, none).size(), 2);
    CHECK(!items[1].isPart());
}

TEST(rowsOfASwitchAreHiddenWhileItIsOff) {
    static bool isOn;
    static constexpr Item items[] = {
        Toggle("Hole", isOn),
        Number("Size", number, range).partOf(isOn),
        Section("Only while on"),
        Action("Move", act).partOf(isOn),
        Section("Others"),
        Action("Run", act),
        Action("Last", act).partOf([] { return number == 3; }),
    };
    static constexpr Page page = {.title = "Holes", .items = items};
    isOn = false;
    number = 0;
    const PinnedRows none;
    const RowOrder off(page, none);
    CHECK_EQUAL(off.size(), 3);
    CHECK_EQUAL(off.rowAt(0), 0);
    CHECK_EQUAL(off.rowAt(1), 4);
    CHECK_EQUAL(off.rowAt(2), 5);
    CHECK_EQUAL(off.placeOf(5), 2);
    CHECK_EQUAL(off.positionOf(2), 2);
    number = 3;
    CHECK_EQUAL(RowOrder(page, none).size(), 4);
    CHECK(items[1].isPart());
    CHECK(items[6].isPart());
    isOn = true;
    const RowOrder all(page, none);
    CHECK_EQUAL(all.size(), count(items));
    for (int32_t row = 0; row < count(items); row++) {
        CHECK_EQUAL(all.placeOf(row), row);
        CHECK_EQUAL(all.rowAt(row), row);
    }

    /* A pinned row stays, and the cursor of one that is hidden goes to the row above it. */
    isOn = false;
    number = 0;
    const PinnedRows pinned = {.rows = {1}, .count = 1};
    const RowOrder withPin(page, pinned);
    CHECK_EQUAL(withPin.rowAt(1), 1);
    CHECK_EQUAL(withPin.size(), 6);
    isOn = true;
    Menu menu(page, 10);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 1);
    isOn = false;
    menu.tap(0);
    CHECK_EQUAL(menu.cursor(), 0);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.cursor(), 5);
}

TEST(aPageLeavesOutWhatIsNotThere) {
    static bool isFull[3];
    static constexpr auto isSlotFull = [](const Item &item) { return item.context<bool>(); };
    static constexpr Item items[] = {
        Section("Slots").thereWhile([](const Item & /*item*/) { return isFull[0]; }),
        Action("First", act).with(&isFull[0]).thereWhile(isSlotFull),
        Action("Second", act).with(&isFull[1]).thereWhile(isSlotFull),
        Action("Third", act).with(&isFull[2]).thereWhile(isSlotFull),
        Action("Save", act),
    };
    static constexpr Page page = {.title = "Slots", .items = items};
    isFull[0] = false;
    isFull[1] = isFull[2] = true;
    CHECK(!items[1].isPart());
    const PinnedRows none;
    CHECK_EQUAL(RowOrder(page, none).size(), 3);
    CHECK_EQUAL(RowOrder(page, none).rowAt(0), 2);

    Menu menu(page, 10);
    CHECK_EQUAL(menu.cursor(), 2);
    menu.tap(buttons::padDown);
    isFull[2] = false;
    menu.tap(0);
    CHECK_EQUAL(menu.cursor(), 2);
    isFull[1] = false; /* no row above it is there */
    menu.tap(0);
    CHECK_EQUAL(menu.cursor(), 4);
}

TEST(writesTheValuesOfItems) {
    toggle = true;
    number = 2;
    choice = 1;
    CHECK_EQUAL(valueOf(rootItems[0]), ""); /* the renderer draws the switch */
    CHECK_EQUAL(valueOf(rootItems[1]), "2%");
    CHECK_EQUAL(valueOf(rootItems[2]), "B");
    CHECK_EQUAL(valueOf(rootItems[3]), ""); /* and the arrow */
    CHECK_EQUAL(valueOf(longItems[0]), "");
}

TEST(aFunctionCanAskForItsItem) {
    static int32_t received;
    static constexpr int32_t amount = 500;
    static constexpr Item items[] = {
        Action("Give", [](const Item &item) { received = item.context<int32_t>(); }).with(&amount),
    };
    static constexpr Page page = {.title = "Page", .items = items};
    Menu menu(page);
    menu.tap(buttons::cross);
    CHECK_EQUAL(received, 500);
}

TEST(crossConfirmsAValue) {
    static constexpr Item items[] = {
        Choice("Give", choice, options).onChange(change).onConfirm(act),
        Number("Boost", number, range).onConfirm(act),
    };
    static constexpr Page page = {.title = "Page", .items = items};
    Menu menu(page);
    CHECK(menu.tap(buttons::padRight).changed);
    CHECK(menu.tap(buttons::cross).acted);
    CHECK_EQUAL(choice, 1);
    CHECK_EQUAL(changes, 1);
    CHECK_EQUAL(actions, 1);
    menu.tap(buttons::padDown);
    menu.tap(buttons::cross);
    CHECK_EQUAL(actions, 2);
    CHECK_EQUAL(number, 0);
}

TEST(crossOnANumberAsksForOne) {
    static constexpr Item items[] = {
        Number("Number", number, range).onChange(change),
        Number("Boost", number, range).onConfirm(act),
        Toggle("Toggle", toggle),
    };
    static constexpr Page page = {.title = "Page", .items = items};
    Menu menu(page);
    CHECK(!menu.tap(buttons::cross).typed);
    menu.navigation.setTyping(true);
    CHECK(menu.step(buttons::cross, buttons::cross).typed == &items[0]);
    CHECK_EQUAL(changes, 0);
    menu.step(0);
    menu.tap(buttons::padDown);
    CHECK(menu.step(buttons::cross, buttons::cross).acted);
    menu.step(0);
    menu.tap(buttons::padDown);
    CHECK(menu.step(buttons::cross, buttons::cross).changed);
}

TEST(aTypedNumberComesIntoItsRange) {
    static float size;
    static constexpr FloatRange sizes = {.min = -1.0F, .max = 2.0F, .step = 0.25F, .initial = 1.0F, .decimals = 2};
    static constexpr Item whole = Number("Number", number, range).onChange(change);
    static constexpr Item decimal = Number("Size", size, sizes);
    changes = 0;
    CHECK(setTyped(whole, " 2 "));
    CHECK_EQUAL(number, 2);
    CHECK_EQUAL(changes, 1);
    CHECK(setTyped(whole, "999999999999999999"));
    CHECK_EQUAL(number, 3);
    CHECK(setTyped(whole, "-5"));
    CHECK_EQUAL(number, 0);
    for (const char *text : {"", " ", "abc", "1.5", "1x", "18000000000000000000"}) {
        CHECK(!setTyped(whole, text));
    }
    CHECK_EQUAL(number, 0);
    CHECK_EQUAL(changes, 3);

    CHECK(setTyped(decimal, "1,3"));
    CHECK_EQUAL(size, 1.3F);
    CHECK(setTyped(decimal, "-.5"));
    CHECK_EQUAL(size, -0.5F);
    CHECK(setTyped(decimal, "7"));
    CHECK_EQUAL(size, 2.0F);
    CHECK(!setTyped(decimal, "1.2.3"));
    char text[16];
    TextWriter out(text);
    writeTyped(decimal, out);
    CHECK_EQUAL(out.text(), "2.00");
}

TEST(aPageCanChangeItsItems) {
    static constexpr Item entries[] = {Info("a", nullptr), Info("b", nullptr), Info("c", nullptr), Info("d", nullptr)};
    static Page list;
    static int32_t entryCount;
    static int32_t opened;
    static constexpr Item items[] = {Submenu("List", list)};
    static constexpr Page root = {.title = "Root", .items = items};
    list = {
        .title = "List",
        .items = entries,
        .opened =
            [](const Page &page) {
                CHECK(&page == &list);
                list.items = {entries, entryCount};
                opened++;
            },
    };
    entryCount = 4;
    opened = 0;
    Menu menu(root);
    CHECK_EQUAL(opened, 0);
    menu.tap(buttons::cross);
    CHECK_EQUAL(opened, 1);
    menu.tap(buttons::padUp);
    CHECK_EQUAL(menu.cursor(), 3);

    list.items = {entries, 2};
    menu.step(0);
    CHECK_EQUAL(menu.cursor(), 1);

    entryCount = 0;
    menu.tap(test::openCombo, 2);
    CHECK_EQUAL(opened, 2);
    CHECK_EQUAL(menu.cursor(), 0);
    CHECK(!menu.tap(buttons::cross).acted);
    CHECK(menu.tap(buttons::circle).moved);
}

TEST(itemsNeedTheirOffsets) {
    static constexpr Item items[] = {
        Toggle("Known", toggle).needs(needs<addresses::playerPed>),
        Action("Unknown", act).needs(needs<addresses::playerPed, addresses::warp>),
    };
    static constexpr Page page = {.title = "Page", .items = items};
    test::startWithoutHud();
    test::remove(addresses::warp);
    Menu menu(page);
    CHECK(menu.tap(buttons::cross).changed);
    menu.tap(buttons::padDown);
    CHECK(!menu.tap(buttons::cross).acted);
    CHECK_EQUAL(actions, 0);
    CHECK_EQUAL(valueOf(items[1]), "Unavailable");
}

TEST(categoriesStayBesideTheMenu) {
    Menu menu(nestedPage);
    CHECK(!menu.navigation.categories());
    menu.navigation.setCategories(true);
    menu.step(0);
    CHECK(menu.navigation.categories());
    CHECK_EQUAL(menu.navigation.categories()->cursor, 0);
    CHECK(menu.navigation.top().page == &innerPage);
    CHECK(menu.navigation.isOnFirstPage());
    CHECK(&menu.navigation.searchedPage() == &nestedPage);

    CHECK(menu.tap(buttons::r1).moved);
    CHECK_EQUAL(menu.navigation.categories()->cursor, 1);
    CHECK(menu.navigation.top().page == &statsPage);
    menu.tap(buttons::r1);
    CHECK_EQUAL(menu.navigation.categories()->cursor, 0);
    menu.tap(buttons::l1);
    CHECK(menu.navigation.top().page == &statsPage);
}

TEST(aPageBesideTheCategoriesHasItsOwnNumberOfRows) {
    static constexpr Item items[] = {Submenu("Long", longPage), Submenu("Nested", nestedPage)};
    static constexpr Page root = {.title = "Root", .items = items};
    Menu menu(root);
    menu.navigation.setVisibleRows({.usual = 4, .besideCategories = 7, .inWindow = 4});
    CHECK_EQUAL(menu.navigation.visibleRows(), 4);
    CHECK_EQUAL(menu.navigation.firstPageRows(), 2);
    menu.navigation.setCategories(true);
    menu.step(0);
    CHECK_EQUAL(menu.navigation.visibleRows(), 7);
    menu.tap(buttons::padDown, 6);
    CHECK_EQUAL(menu.scroll(), 0);
    menu.tap(buttons::padDown);
    CHECK_EQUAL(menu.scroll(), 1);
}

TEST(aCategoryIsLeftFromAnyPageAndClosedFromItsOwn) {
    Menu menu(nestedPage);
    menu.navigation.setCategories(true);
    menu.step(0);
    menu.tap(buttons::r1);
    menu.tap(buttons::cross);
    CHECK(!menu.navigation.isOnFirstPage());
    CHECK(&menu.navigation.searchedPage() == &innerPage);
    menu.tap(buttons::circle);
    CHECK(menu.navigation.top().page == &statsPage);
    CHECK(menu.navigation.isOnFirstPage());

    menu.tap(buttons::cross);
    menu.tap(buttons::l1);
    CHECK_EQUAL(menu.navigation.categories()->cursor, 0);
    CHECK(menu.navigation.isOnFirstPage());
    CHECK(menu.tap(buttons::circle).closed);
    menu.tap(test::openCombo);
    CHECK(menu.navigation.top().page == &innerPage);

    menu.navigation.setCategories(false);
    menu.tap(buttons::circle);
    CHECK(menu.navigation.isOpen());
    CHECK(menu.navigation.top().page == &nestedPage);
}

TEST(theCategoriesUseTwoMoreButtons) {
    Menu menu(nestedPage);
    CHECK_EQUAL(menu.navigation.usedButtons(), navigationButtons);
    menu.navigation.setCategories(true);
    menu.step(0);
    CHECK_EQUAL(menu.navigation.usedButtons(), navigationButtons | buttons::l1 | buttons::r1);
}

TEST(aFirstPageWithoutSubmenusHasNoCategories) {
    Menu menu(longPage);
    menu.navigation.setCategories(true);
    menu.tap(buttons::r1);
    CHECK(!menu.navigation.categories());
    CHECK(menu.navigation.top().page == &longPage);
    CHECK(menu.tap(buttons::circle).closed);
}
