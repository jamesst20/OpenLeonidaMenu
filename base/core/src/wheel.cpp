#include "core/wheel.hpp"

#include "core/button_use.hpp"
#include "core/keyboard.hpp"
#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/play.hpp"
#include "core/row_id.hpp"
#include "core/shortcuts.hpp"
#include "core/wheel_rows.hpp"
#include "core/wheel_view.hpp"
#include "ol/angle.hpp"
#include "ol/feedback.hpp"
#include "ol/game.hpp"

namespace ol {

namespace {

/* Together with R3. The other hand is then free to point. */
constexpr uint32_t wheelButtons[] = {buttons::padLeft, buttons::padDown, buttons::padUp, buttons::padRight};
constexpr const char *buttonNames[] = {
    "R3 + D-pad Left", "R3 + D-pad Down", "R3 + D-pad Up", "R3 + D-pad Right", nullptr,
};
static_assert(count(buttonNames) == count(wheelButtons) + 1, "every button needs a name");

constexpr int32_t none = -1;

constexpr int32_t wrap(int32_t index, int32_t size) {
    return ((index % size) + size) % size;
}

/* --- What is on it --------------------------------------------------------------------------- */

int32_t buttonChoice; /* index into wheelButtons */

/* The rows of one page. There is one more than there are slices, for a row that takes the place of another. */
class SliceRows {
  public:
    /* In the order of the places on the wheel. Those behind them are free. */
    [[nodiscard]] RowCopy &operator[](int32_t place) { return rows_[order_[place]]; }

    void swap(int32_t a, int32_t b) {
        const int32_t before = order_[a];
        order_[a] = order_[b];
        order_[b] = before;
    }

    /* Those behind it move up. */
    void remove(int32_t place) {
        for (int32_t i = place; i < mostSlices; i++) {
            swap(i, i + 1);
        }
    }

  private:
    RowCopy rows_[mostSlices + 1];
    int32_t order_[mostSlices + 1] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
};

SliceRows pages[wheelPageCount];
RowCopy added;                    /* the one that needs room, while replacing */
int32_t shownPage;                /* or the one that was shown last */
int32_t placeOfSlice[mostSlices]; /* they differ when the menu no longer has one of the rows */

RowPaths &shownPaths() {
    return wheelRows.on(shownPage);
}

SliceRows &shownRows() {
    return pages[shownPage];
}

void updateRows() {
    for (int32_t page = 0; page < wheelPageCount; page++) {
        const RowPaths &paths = wheelRows.on(page);
        const int32_t size = paths.size();
        for (int32_t place = 0; place < size; place++) {
            pages[page][place].update(paths.at(place));
        }
    }
}

/* Whether a page has a row that can be used. */
bool isUsable(int32_t page) {
    const int32_t size = wheelRows.on(page).size();
    for (int32_t place = 0; place < size; place++) {
        if (pages[page][place].isThere) {
            return true;
        }
    }
    return false;
}

/* While arranging, the player can go to every page. */
bool hasOtherPage(bool isArranged) {
    int32_t others = 0;
    for (int32_t page = 0; page < wheelPageCount; page++) {
        others += page != shownPage && (isArranged || isUsable(page)) ? 1 : 0;
    }
    return others > 0;
}

/* A row that is gone only gets a slice while the player arranges them, to take it off. */
void showSlices(bool isArranged) {
    const int32_t all = shownPaths().size();
    int32_t size = 0;
    for (int32_t place = 0; place < all; place++) {
        const RowCopy &row = shownRows()[place];
        if (isArranged || row.isThere) {
            wheelView.slices[size].store(&row.item);
            placeOfSlice[size++] = place;
        }
    }
    wheelView.size.store(size);
    wheelView.page.store(hasOtherPage(isArranged) ? shownPage + 1 : 0);
}

/* Returns false when there is no other page to go to. */
bool turnPage(int32_t step, bool isArranged) {
    int32_t page = shownPage;
    do {
        page = wrap(page + step, wheelPageCount);
    } while (page != shownPage && !isArranged && !isUsable(page));
    const bool isOther = page != shownPage;
    shownPage = page;
    return isOther;
}

RowText nextNameOf(const Item::ChoiceValue &choice) {
    const int32_t size = choice.names.size();
    return size > 0 ? textAt(choice.names, (*choice.index + 1) % size) : RowText();
}

/* --- Pointing -------------------------------------------------------------------------------- */

int32_t sliceAt(const Stick &stick) {
    const int32_t size = wheelView.size.load();
    const float share = fullTurn / static_cast<float>(size);
    const float clockwise = -headingOf(static_cast<float>(stick.x), -static_cast<float>(stick.y));
    return static_cast<int32_t>(withinTurn(clockwise + (share * 0.5F)) / share) % size;
}

/* Whether a stick is moved at least this far, of 128. */
bool isTilted(const Stick &stick, int32_t least) {
    return (stick.x * stick.x) + (stick.y * stick.y) >= least * least;
}

int32_t chosenSlice = none;

/* A slice stays chosen when the stick is let go of. */
void point(const Stick &stick) {
    constexpr int32_t pointing = 64;
    if (isTilted(stick, pointing) && wheelView.size.load() > 0) {
        chosenSlice = sliceAt(stick);
    }
}

/* --- Opening, using and closing -------------------------------------------------------------- */

constexpr uint32_t closeButtons = buttons::circle | buttons::options;
constexpr uint32_t pageButtons = buttons::l1 | buttons::r1;

bool isUsed; /* whether the menu has the feature */
bool canOpen;
uint32_t withheld;   /* buttons that nobody else sees before they are let go of */
int32_t stickFrames; /* that the right stick may still stay with us after closing */
uint64_t changedAt;  /* microseconds */
FoundPage openedPage;

uint32_t combo() {
    return buttons::r3 | wheelButtons[buttonChoice];
}

/* How far a pair of buttons moves something in this frame. */
int32_t stepOf(const Input &input, uint32_t back, uint32_t forward) {
    return (input.isPressed(forward) ? 1 : 0) - (input.isPressed(back) ? 1 : 0);
}

/* Whether nothing else happens on these buttons. */
bool isComboFree(const WheelConditions &conditions) {
    return (conditions.claimed & wheelButtons[buttonChoice]) == 0;
}

/* On the page that was shown last, if it still has a row to use. */
bool open() {
    updateRows();
    if (!isUsable(shownPage) && !turnPage(1, false)) {
        return false;
    }
    showSlices(false);
    chosenSlice = none;
    wheelView.mode.store(WheelMode::Open);
    return true;
}

void close() {
    constexpr int32_t mostStickFrames = 30;
    stickFrames = mostStickFrames;
    wheelView.mode.store(WheelMode::Closed);
}

void useRow(const RowCopy &row, WheelFrame &frame) {
    const RowUse use = useRowAt(row.path);
    frame.used = use.result != UsedRow::Gone && use.result != UsedRow::Unavailable;
    if (use.result == UsedRow::Opens) {
        openedPage = use.page;
        frame.steps = {openedPage.steps, openedPage.stepCount};
    } else if (use.result == UsedRow::Changed) {
        wheelView.changed.store(&row.item);
        changedAt = clockMicroseconds();
    }
}

/* While it is open: goes to another page, points, and closes. */
void followPlayer(const Input &controller, bool canStay, WheelFrame &frame) {
    const bool isLetGo = !controller.isHeld(wheelButtons[buttonChoice]);
    const bool isEnded = !canStay || controller.isPressed(closeButtons) || !isPlayerAlive();
    const int32_t step = isLetGo ? 0 : stepOf(controller, buttons::l1, buttons::r1);
    if (step != 0 && turnPage(step, false)) {
        showSlices(false);
        chosenSlice = none;
    }
    point(controller.rightStick);
    if (isEnded || isLetGo) {
        close();
    }
    if (isLetGo && !isEnded && chosenSlice != none) {
        useRow(shownRows()[placeOfSlice[chosenSlice]], frame);
    }
}

/* Nothing else on the screen tells what a value is now, so it stays there for a moment. */
void endChanged() {
    constexpr uint64_t duration = 1'500'000; /* microseconds */
    if (isWheelShown() || clockMicroseconds() - changedAt > duration) {
        wheelView.changed.store(nullptr);
    }
}

/* What the features and the menu get. */
Input withoutOurs(Input input, uint32_t taken) {
    const uint32_t ours = withheld | taken;
    withheld = ours & input.held;
    input.held &= ~ours;
    input.pressed &= ~ours;
    input.released &= ~ours;
    if (wheelTakesRightStick()) {
        input.rightStick = {};
    }
    return input;
}

void explainEmptyWheel() {
    showHelp("The quick wheel is empty. In the menu, press Triangle on a row to put it there.");
}

/* --- Arranging ------------------------------------------------------------------------------- */

constexpr uint32_t arrangeButtons = navigationButtons | buttons::square | pageButtons;

WheelMode mode() {
    return wheelView.mode.load();
}

bool isArranging() {
    return mode() == WheelMode::Arranging || mode() == WheelMode::Replacing;
}

void swapPlaces(int32_t a, int32_t b) {
    const int32_t first = a < b ? a : b;
    const int32_t last = a < b ? b : a;
    shownPaths().move(last, first);
    shownPaths().move(first + 1, last);
    shownRows().swap(a, b);
}

/* The new row gets ready behind the others. */
void replaceChosen() {
    shownRows()[mostSlices].update(added.path);
    shownPaths().remove(chosenSlice);
    shownPaths().insert(chosenSlice, added.path);
    shownRows().swap(chosenSlice, mostSlices);
    showSlices(true);
    wheelView.mode.store(WheelMode::Arranging);
}

void takeOffChosen() {
    shownPaths().remove(chosenSlice);
    shownRows().remove(chosenSlice);
    showSlices(true);
    const int32_t last = shownPaths().size() - 1; /* none when the page is empty */
    chosenSlice = chosenSlice < last ? chosenSlice : last;
}

void moveChosen(int32_t step) {
    const int32_t next = wrap(chosenSlice + step, shownPaths().size());
    if (next != chosenSlice) {
        swapPlaces(chosenSlice, next);
        chosenSlice = next;
        showSlices(true);
    }
}

void arrangeOtherPage(int32_t step) {
    turnPage(step, true);
    showSlices(true);
    const bool startsChosen = mode() == WheelMode::Arranging && shownPaths().size() > 0;
    chosenSlice = startsChosen ? 0 : none;
}

/* Returns false when the player is done. */
bool arrange(const Input &input) {
    if (const int32_t step = stepOf(input, buttons::l1, buttons::r1); step != 0) {
        arrangeOtherPage(step);
    }
    point(input.rightStick);
    if (const int32_t step = stepOf(input, buttons::padUp, buttons::padDown); step != 0 && shownPaths().size() > 0) {
        chosenSlice = chosenSlice == none ? 0 : wrap(chosenSlice + step, shownPaths().size());
    }
    if (input.isPressed(buttons::circle)) {
        return false;
    }
    if (mode() == WheelMode::Replacing) {
        if (input.isPressed(buttons::cross) && chosenSlice != none) {
            replaceChosen();
        }
        return true;
    }
    if (input.isPressed(buttons::cross)) {
        return false;
    }
    if (chosenSlice != none) {
        moveChosen(stepOf(input, buttons::padLeft, buttons::padRight));
        if (input.isPressed(buttons::square)) {
            takeOffChosen();
        }
    }
    return wheelRows.size() > 0;
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Item items[] = {
    Choice("Hold to open", buttonChoice, buttonNames).about("Skips the buttons that open the menu"),
    Info("Rows on it", [](TextWriter &out) { out.write("{1} of {2}", wheelRows.size(), mostOnWheel); })
        .about("Eight on each of its five pages"),
    Action("Arrange the wheel", [] { arrangeWheel({}); }).about("Move its rows, or take them off"),
};

constexpr Setting settings[] = {
    {"quick_wheel_rows", wheelRows.saved(0)},   {"quick_wheel_rows_2", wheelRows.saved(1)},
    {"quick_wheel_rows_3", wheelRows.saved(2)}, {"quick_wheel_rows_4", wheelRows.saved(3)},
    {"quick_wheel_rows_5", wheelRows.saved(4)}, {"quick_wheel_button", buttonChoice, buttonNames, 0},
};
static_assert(wheelPageCount == 5, "every page is saved");

int32_t choiceBefore;

/* Looks at each button once, from the `first` one on. Returns false when none is free. A hotkey can make room. */
bool goToFreeButton(uint32_t openCombo, int32_t first, int32_t step, bool keepsHotkeys) {
    const int32_t size = count(wheelButtons);
    for (int32_t i = 0; i < size; i++) {
        const int32_t place = wrap(first + (i * step), size);
        const uint32_t both = buttons::r3 | wheelButtons[place];
        if (both != openCombo && !otherUserOf(both) && !(keepsHotkeys && isHotkey(both))) {
            buttonChoice = place;
            return true;
        }
    }
    return false;
}

void followPlayersChoice(uint32_t openCombo, int32_t wanted) {
    const int32_t before = buttonChoice;
    const bool isBack = wanted == wrap(before - 1, count(wheelButtons));
    if (!goToFreeButton(openCombo, wanted, isBack ? -1 : 1, true) || buttonChoice == before) {
        showProblem("The other buttons are already in use.");
    }
}

void makeRoomForMenu(uint32_t openCombo) {
    if (!goToFreeButton(openCombo, buttonChoice, 1, true) && !goToFreeButton(openCombo, buttonChoice, 1, false)) {
        buttonChoice = wrap(buttonChoice + 1, count(wheelButtons));
    }
    showNotice({"The quick wheel is on {1} now", MenuText{buttonNames[buttonChoice]}});
}

void avoidUsedButtons(uint32_t openCombo) {
    const int32_t wanted = buttonChoice;
    buttonChoice = choiceBefore; /* until it is sure, as a hotkey makes room for what the wheel has */
    if (wanted != buttonChoice) {
        followPlayersChoice(openCombo, wanted);
    }
    if (combo() == openCombo) {
        makeRoomForMenu(openCombo);
    }
    choiceBefore = buttonChoice;
}

} // namespace

const Feature quickWheelFeature = {
    .settings = settings,
    .render = renderWheel,
    .hudGone = forgetWheelObjects,
    .leaveHud = takeWheelOutOfHud,
};

const Page quickWheelPage = {.title = "Quick wheel", .items = items};

namespace {

/* What letting go does with a row. */
void writeUse(TextWriter &out, const Item &item) {
    if (!item.isAvailable()) {
        out.write("Does not work in this version of the game");
    } else if (item.confirmFunction() || item.kind() == ItemKind::Action) {
        out.write("Let go to use it");
    } else if (item.isSwitch()) {
        out.write(item.switchState() == SwitchState::On ? "Let go to switch it off" : "Let go to switch it on");
    } else if (item.kind() == ItemKind::Choice) {
        out.write("Let go for {1}", nextNameOf(item.choice()));
    } else {
        out.write("Let go to open");
    }
}

} // namespace

void writeWheelNotes(TextWriter &first, TextWriter &second, WheelMode mode, const Item *chosen) {
    const Item *const waiting = wheelView.added.load();
    if (mode == WheelMode::Replacing && waiting) {
        first.write(chosen ? "Cross: put here" : "Full: choose a place for");
        second.append(waiting->labelText());
    } else if (wheelView.size.load() == 0) {
        first.write("Nothing on this page");
    } else if (!chosen) {
        first.write("Point with the right stick");
    } else if (mode == WheelMode::Arranging) {
        first.write("Left / Right: move it");
        second.write("Square: take off, Cross: done");
    } else {
        writeUse(first, *chosen);
    }
}

bool isQuickWheelOpen() {
    return mode() == WheelMode::Open;
}

uint32_t quickWheelButtons() {
    return isUsed ? combo() : 0;
}

void resetWheel() {
    isUsed = isInMenu(quickWheelFeature);
    choiceBefore = buttonChoice;
    shownPage = 0;
    canOpen = false;
    withheld = 0;
    close();
    wheelView.changed.store(nullptr);
    endNotice();
    stickFrames = 0;
}

WheelFrame updateWheel(const Input &controller, const WheelConditions &conditions) {
    WheelFrame frame = {.input = controller};
    if (!isUsed) {
        return frame;
    }
    avoidUsedButtons(conditions.openCombo);
    const bool isForHotkey = areAllHeld(controller.held, conditions.hotkeyGuard);
    const bool opensMenu = !isForHotkey && isCompleted(controller, conditions.openCombo);
    const bool canShow = !wasGamePaused() && conditions.canShow && !isTyping() && !opensMenu;
    uint32_t taken = 0;
    stickFrames = stickFrames > 0 && isTilted(controller.rightStick, 40) ? stickFrames - 1 : 0;
    canOpen = isComboFree(conditions);
    if (isArranging()) {
        taken = arrangeButtons;
        if (!canShow || !conditions.isMenuOpen || !arrange(controller)) {
            close();
        }
    } else if (isWheelShown()) {
        taken = combo() | closeButtons | pageButtons;
        followPlayer(controller, canShow && !conditions.isMenuOpen, frame);
    } else if (canShow && canOpen && !conditions.isMenuOpen && !isForHotkey && isCompleted(controller, combo()) &&
               isPlayerAlive()) {
        taken = combo() | closeButtons;
        if (open()) {
            taken |= pageButtons;
        } else {
            explainEmptyWheel();
        }
    }
    wheelView.chosen.store(chosenSlice);
    endChanged();
    if (opensMenu) {
        withheld = 0; /* the menu needs them */
    } else {
        frame.input = withoutOurs(controller, taken);
    }
    return frame;
}

uint32_t wheelCombo() {
    return isUsed && canOpen ? combo() : 0;
}

uint32_t wheelButtonsToHide() {
    if (isArranging()) {
        return arrangeButtons;
    }
    return isWheelShown() ? combo() | buttons::circle | pageButtons : 0;
}

bool wheelTakesRightStick() {
    return isWheelShown() || stickFrames > 0;
}

bool isWheelShown() {
    return mode() != WheelMode::Closed;
}

bool isArrangingWheel() {
    return isArranging();
}

void arrangeWheel(const RowPath &path) {
    if (path && !wheelRows.find(path)) {
        wheelRows.add(path, shownPage);
    }
    if (wheelRows.size() == 0) {
        showNotice("The wheel is empty: Triangle on any row adds it");
        return;
    }
    const WheelPlace found = wheelRows.find(path);
    const bool isFull = path && !found;
    if (found) {
        shownPage = found.page;
    }
    if (isFull) {
        added.update(path);
        wheelView.added.store(&added.item);
    }
    updateRows();
    showSlices(true);
    const int32_t first = isFull || shownPaths().size() == 0 ? none : 0;
    chosenSlice = found ? found.place : first;
    wheelView.chosen.store(chosenSlice);
    wheelView.mode.store(isFull ? WheelMode::Replacing : WheelMode::Arranging);
}

} // namespace ol
