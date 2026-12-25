#include "core/wheel.hpp"

#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/page_tree.hpp"
#include "core/wheel_view.hpp"
#include "ol/angle.hpp"
#include "ol/game.hpp"
#include "ol/keyboard.hpp"
#include "ol/player.hpp"

namespace ol {

namespace {

/* Together with R3. The other hand is then free to point. */
constexpr uint32_t wheelButtons[] = {buttons::padLeft, buttons::padDown, buttons::padUp, buttons::padRight};
constexpr const char *buttonNames[] = {
    "R3 + D-pad Left", "R3 + D-pad Down", "R3 + D-pad Up", "R3 + D-pad Right", nullptr,
};
static_assert(count(buttonNames) == count(wheelButtons) + 1, "every button needs a name");

constexpr int32_t none = -1;

/* --- What is on it --------------------------------------------------------------------------- */

int32_t buttonChoice;           /* index into wheelButtons */
uint32_t saved[mostSlices * 2]; /* a RowKey for each row, without gaps between them */

uint32_t *savedAt(int32_t place) {
    return &saved[static_cast<size_t>(place) * 2];
}

RowKey keyAt(int32_t place) {
    return {.page = savedAt(place)[0], .row = savedAt(place)[1]};
}

void setKey(int32_t place, const RowKey &key) {
    savedAt(place)[0] = key.page;
    savedAt(place)[1] = key.row;
}

int32_t savedRows() {
    int32_t size = 0;
    while (size < mostSlices && keyAt(size)) {
        size++;
    }
    return size;
}

int32_t placeOf(const RowKey &key) {
    for (int32_t i = 0; i < savedRows(); i++) {
        if (keyAt(i) == key) {
            return i;
        }
    }
    return none;
}

/* Those in between make room. */
void moveKey(int32_t from, int32_t to) {
    const RowKey key = keyAt(from);
    const int32_t step = from < to ? 1 : -1;
    for (int32_t i = from; i != to; i += step) {
        setKey(i, keyAt(i + step));
    }
    setKey(to, key);
}

/* The rows may be somewhere else since the last time. One that the menu does not have any more gets no slice. */
void findSlices() {
    int32_t size = 0;
    for (int32_t i = 0; i < savedRows(); i++) {
        if (const FoundRow row = findRow(menuDefinition.firstPage, keyAt(i))) {
            wheelView.slices[size++] = {.page = row.page, .item = row.item};
        }
    }
    wheelView.size.store(size);
}

const char *nextNameOf(const Item::ChoiceValue &choice) {
    const int32_t size = choice.names.size();
    return size > 0 ? choice.names[(*choice.index + 1) % size] : "";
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

class Pointer {
  public:
    void start() { *this = {}; }

    /* A stick that is let go of together with the button is back in the middle first. So the slice stays chosen for a
     * moment. */
    void move(const Stick &stick) {
        constexpr int32_t pointing = 64;
        constexpr int32_t inTheMiddle = 40;
        constexpr int32_t graceFrames = 6;
        if (isTilted(stick, pointing)) {
            slice_ = sliceAt(stick);
            framesInTheMiddle_ = 0;
        } else if (!isTilted(stick, inTheMiddle) && ++framesInTheMiddle_ > graceFrames) {
            slice_ = none;
        }
    }

    [[nodiscard]] int32_t slice() const { return slice_; }

  private:
    int32_t slice_ = none;
    int32_t framesInTheMiddle_ = 0;
};

/* --- Opening, using and closing -------------------------------------------------------------- */

constexpr uint32_t closeButtons = buttons::circle | buttons::options;

bool isInMenu; /* whether the menu has the feature */
bool isOpen;
bool canOpen;
Pointer pointer;
uint32_t withheld;   /* buttons that nobody else sees before they are let go of */
int32_t stickFrames; /* that the right stick may still stay with us after closing */
uint64_t lastUpdate; /* microseconds */
uint64_t changedAt;
int32_t steps[FoundRow::mostSteps + 1];

uint32_t combo() {
    return buttons::r3 | wheelButtons[buttonChoice];
}

/* Whether nothing else happens on these buttons. */
bool isComboFree(const WheelConditions &conditions) {
    return combo() != conditions.openCombo && (conditions.claimed & wheelButtons[buttonChoice]) == 0;
}

/* In this frame, the last of these buttons went down. */
bool isCompleted(const Input &input, uint32_t combo) {
    return combo != 0 && (input.held & combo) == combo && input.isPressed(combo);
}

/* R3 comes first. Otherwise the game is already doing something with the other button. */
bool isAskedFor(const Input &input) {
    return isCompleted(input, combo()) && input.isPressed(wheelButtons[buttonChoice]);
}

bool isPlayerAlive() {
    return !natives::entityHealth.isKnown() || Player::current().isAlive();
}

/* The scripts stand still in the pause menu. */
bool wasPaused() {
    constexpr uint64_t longestFrame = 300'000; /* microseconds */
    const uint64_t now = clockMicroseconds();
    const bool paused = now - lastUpdate > longestFrame;
    lastUpdate = now;
    return paused;
}

void open() {
    for (int32_t i = 0; i < wheelView.size.load(); i++) {
        const Page &page = *wheelView.slices[i].page;
        if (page.opened) {
            page.opened(page);
        }
    }
    pointer.start();
    isOpen = true;
}

void close() {
    constexpr int32_t mostStickFrames = 30;
    isOpen = false;
    stickFrames = mostStickFrames;
    wheelView.isOpen.store(false);
}

void useRow(const PageRow &row, WheelFrame &frame) {
    if (!row.item->isAvailable()) {
        return;
    }
    frame.used = true;
    if (row.item->kind() == ItemKind::Submenu && !row.item->confirmFunction()) {
        const FoundRow found = findRow(menuDefinition.firstPage, keyOf(*row.page, *row.item));
        for (int32_t i = 0; i < found.stepCount; i++) {
            steps[i] = found.steps[i];
        }
        steps[found.stepCount] = static_cast<int32_t>(row.item - row.page->items.begin());
        frame.steps = {steps, found.stepCount + 1};
    } else if (useItem(*row.item) == ItemUse::Changed) {
        wheelView.changed.store(row.item);
        changedAt = clockMicroseconds();
    }
}

/* Nothing else on the screen tells what a value is now, so it stays there for a moment. */
void endChanged() {
    constexpr uint64_t duration = 1'500'000; /* microseconds */
    if (isOpen || clockMicroseconds() - changedAt > duration) {
        wheelView.changed.store(nullptr);
    }
}

/* What the features and the menu get. */
Input withoutOurs(Input input, bool hasControl) {
    const uint32_t ours = withheld | (hasControl ? combo() | closeButtons : 0);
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
    showHelp("The quick wheel is empty. In the menu, press ~INPUT_SCRIPT_RUP~ on a row to put it there.");
}

/* --- The page -------------------------------------------------------------------------------- */

int32_t moving = none; /* the row that goes where the player presses Cross next */

void showsNothing(TextWriter & /*out*/) {}

void showsMoving(TextWriter &out) {
    out.append("Moving");
}

void showsButtons(TextWriter &out) {
    out.append(canOpen ? "Free" : "Taken, choose others");
}

constexpr int32_t fixedRows = 4;

/* The rows on the wheel follow after the fixed ones. */
Item items[fixedRows + mostSlices] = {
    Section("Shortcut"),
    Choice("Hold to open", buttonChoice, buttonNames),
    Info("These buttons are", showsButtons),
    Section(""),
};

void fillPage();

void move(const Item &item) {
    const auto place = static_cast<int32_t>(&item - items) - fixedRows;
    if (place < 0 || place >= savedRows()) {
        return; /* found by a search, and taken off since */
    }
    if (moving == none) {
        moving = place;
        showNotice("Now press Cross on the row whose place it takes");
    } else {
        moveKey(moving, place);
        moving = none;
    }
    fillPage();
}

void fillPage() {
    const int32_t size = savedRows();
    items[fixedRows - 1] = Section(size > 0 ? "Clockwise from the top" : "Empty: Triangle on any row adds it");
    for (int32_t i = 0; i < size; i++) {
        const FoundRow row = findRow(menuDefinition.firstPage, keyAt(i));
        items[fixedRows + i] =
            Info(row ? row.item->label() : "No longer in the menu", i == moving ? showsMoving : showsNothing)
                .onConfirm(move);
    }
    quickWheelPage.items = {items, fixedRows + size};
}

/* The place on the wheel that a row of the page stands for, or none. */
int32_t placeIn(const PageRow &row) {
    const auto place = row.page == &quickWheelPage ? static_cast<int32_t>(row.item - items) - fixedRows : none;
    return place >= 0 ? place : none;
}

/* Why a row cannot go on the wheel, or nullptr. */
const char *refusalOf(const PageRow &row) {
    const ItemKind kind = row.item->kind();
    const bool isUsable = kind == ItemKind::Action || kind == ItemKind::Toggle || kind == ItemKind::Choice ||
                          kind == ItemKind::Submenu || row.item->confirmFunction();
    if (!isUsable || row.page == &quickWheelPage) {
        return "This row cannot go on the quick wheel";
    }
    if (!row.item->isAvailable()) {
        return "This does not work in this version of the game";
    }
    return hasSameRows(*row.page) ? nullptr : "The rows here change, so they cannot go on the quick wheel";
}

void takeOff(int32_t place) {
    const FoundRow row = findRow(menuDefinition.firstPage, keyAt(place));
    const int32_t last = savedRows() - 1;
    moveKey(place, last);
    setKey(last, {});
    char text[128];
    showNotice(TextWriter(text).append(row ? row.item->label() : "The row", " is off the quick wheel").text());
}

void putOn(const PageRow &row, const RowKey &key) {
    const int32_t place = savedRows();
    if (!findRow(menuDefinition.firstPage, key)) {
        showNotice("This row cannot go on the quick wheel");
        return;
    }
    if (place == mostSlices) {
        showNotice("The quick wheel is full (8/8): Triangle on a row that is on it takes that off");
        return;
    }
    setKey(place, key);
    char text[192];
    TextWriter out(text);
    out.append(row.item->label(), " is on the quick wheel (").append(place + 1).append("/8): ");
    if (canOpen) {
        out.append(buttonNames[buttonChoice], " shows it");
    } else {
        out.append("its buttons do something else, choose others under Settings");
    }
    showNotice(out.text());
}

constexpr Setting settings[] = {
    {"quick_wheel", saved},
    {"quick_wheel_button", buttonChoice, buttonNames, 0},
};

} // namespace

const Feature quickWheelFeature = {.settings = settings, .render = renderWheel, .hudGone = forgetWheelObjects};

Page quickWheelPage = {
    .title = "Quick wheel",
    .items = {items, fixedRows},
    .opened =
        [](const Page & /*page*/) {
            moving = none;
            fillPage();
        },
};

void writeWheelNote(TextWriter &out, const Item &item) {
    if (!item.isAvailable()) {
        out.append("Does not work in this version of the game");
    } else if (item.confirmFunction() || item.kind() == ItemKind::Action) {
        out.append("Let go to use it");
    } else if (item.kind() == ItemKind::Toggle) {
        out.append("Let go to switch it ", item.toggle() ? "off" : "on");
    } else if (item.kind() == ItemKind::Choice) {
        out.append("Let go for ", nextNameOf(item.choice()));
    } else {
        out.append("Let go to open");
    }
}

bool isQuickWheelOpen() {
    return isOpen;
}

void resetWheel() {
    isInMenu = false;
    for (const Feature *feature : menuDefinition.features) {
        isInMenu = isInMenu || feature == &quickWheelFeature;
    }
    canOpen = false;
    withheld = 0;
    lastUpdate = clockMicroseconds();
    close();
    wheelView.changed.store(nullptr);
    endNotice();
    stickFrames = 0;
}

WheelFrame updateWheel(const Input &controller, const WheelConditions &conditions) {
    WheelFrame frame = {.input = controller};
    if (!isInMenu) {
        return frame;
    }
    const bool opensMenu = isCompleted(controller, conditions.openCombo);
    const bool canShow = !wasPaused() && conditions.canShow && !conditions.isMenuOpen && !isTyping() && !opensMenu;
    const bool isEnded = !canShow || controller.isPressed(closeButtons) || (isOpen && !isPlayerAlive());
    bool hasControl = isOpen;
    stickFrames = stickFrames > 0 && isTilted(controller.rightStick, 40) ? stickFrames - 1 : 0;
    canOpen = isComboFree(conditions);
    if (isOpen) {
        pointer.move(controller.rightStick);
        const bool isLetGo = !controller.isHeld(wheelButtons[buttonChoice]);
        if (isEnded || isLetGo) {
            close();
        }
        if (isLetGo && !isEnded && pointer.slice() != none) {
            useRow(wheelView.slices[pointer.slice()], frame);
        }
    } else if (canShow && canOpen && isAskedFor(controller) && isPlayerAlive()) {
        hasControl = true;
        findSlices();
        if (wheelView.size.load() == 0) {
            explainEmptyWheel();
        } else {
            open();
        }
    }
    wheelView.chosen.store(pointer.slice());
    wheelView.isOpen.store(isOpen);
    endChanged();
    if (opensMenu) {
        withheld = 0; /* the menu needs them */
    } else {
        frame.input = withoutOurs(controller, hasControl);
    }
    return frame;
}

uint32_t wheelCombo() {
    return isInMenu && canOpen ? combo() : 0;
}

uint32_t wheelButtonsToHide() {
    return isOpen ? combo() | buttons::circle : 0;
}

bool wheelTakesRightStick() {
    return isOpen || stickFrames > 0;
}

uint32_t wheelRowButton() {
    return isInMenu ? buttons::triangle : 0;
}

void changeWheel(const PageRow &row) {
    if (const int32_t place = placeIn(row); place != none) {
        takeOff(place);
        moving = none;
        fillPage();
        return;
    }
    if (const char *refusal = refusalOf(row)) {
        showNotice(refusal);
        return;
    }
    const RowKey key = keyOf(*row.page, *row.item);
    if (const int32_t place = placeOf(key); place != none) {
        takeOff(place);
    } else {
        putOn(row, key);
    }
}

const char *wheelActionOf(const PageRow &row) {
    if (placeIn(row) != none) {
        return "Take off";
    }
    if (refusalOf(row)) {
        return nullptr;
    }
    return placeOf(keyOf(*row.page, *row.item)) != none ? "Off wheel" : "To wheel";
}

} // namespace ol
