#include "core/button_use.hpp"
#include "core/notice.hpp"
#include "core/shortcuts.hpp"
#include "ol/game.hpp"
#include "ol/question.hpp"
#include "ol/quick_wheel.hpp"

namespace ol {

namespace {

constexpr int32_t none = -1;

/* The right thumb holds R3, so the first ones are for the left hand. */
constexpr HotkeyButton allButtons[] = {
    {.button = buttons::padUp, .label = "D-pad Up", .name = "up"},
    {.button = buttons::padDown, .label = "D-pad Down", .name = "down"},
    {.button = buttons::padLeft, .label = "D-pad Left", .name = "left"},
    {.button = buttons::padRight, .label = "D-pad Right", .name = "right"},
    {.button = buttons::l1, .label = "L1", .name = "l1"},
    {.button = buttons::l2, .label = "L2", .name = "l2"},
    {.button = buttons::cross, .label = "Cross", .name = "cross"},
    {.button = buttons::circle, .label = "Circle", .name = "circle"},
    {.button = buttons::square, .label = "Square", .name = "square"},
    {.button = buttons::triangle, .label = "Triangle", .name = "triangle"},
};
constexpr int32_t buttonCount = count(allButtons);

/* What the player holds, the same for all hotkeys. */
struct Hold {
    uint32_t buttons = 0;
    uint32_t hidden = 0; /* see hiddenHoldButton() */
};

/* L1 would open the weapon wheel of the game, and L2 aim. */
constexpr Hold holds[] = {
    {.buttons = buttons::r3 | buttons::r1},
    {.buttons = buttons::r3 | buttons::l1, .hidden = buttons::l1},
    {.buttons = buttons::r3 | buttons::l2, .hidden = buttons::l2},
    {.buttons = buttons::r3},
};
constexpr const char *holdNames[] = {"R3 + R1", "R3 + L1", "R3 + L2", "R3", nullptr};
static_assert(count(holdNames) == count(holds) + 1, "every one needs a name");

int32_t holdChoice; /* index into holds */
int32_t holdBefore; /* in the last frame */

char saved[buttonCount][RowPath::capacity];

constexpr Setting settings[] = {
    {"hotkey_r1_up", saved[0]},
    {"hotkey_r1_down", saved[1]},
    {"hotkey_r1_left", saved[2]},
    {"hotkey_r1_right", saved[3]},
    {"hotkey_r1_l1", saved[4]},
    {"hotkey_r1_l2", saved[5]},
    {"hotkey_r1_cross", saved[6]},
    {"hotkey_r1_circle", saved[7]},
    {"hotkey_r1_square", saved[8]},
    {"hotkey_r1_triangle", saved[9]},
    {"hotkey_hold", holdChoice, holdNames, 0},
};
static_assert(count(settings) == buttonCount + 1, "every button is saved");

/* --- Who goes first -------------------------------------------------------------------------- */

uint32_t claimedWithR3; /* by a feature */

/* What else a button does. */
struct Rival {
    RowText name;
    const char *reason = nullptr; /* or nullptr for nothing */

    explicit operator bool() const { return reason; }
};

Rival rivalOf(uint32_t button) {
    if ((hotkeyHold() & button) != 0) {
        return {.name = "Held", .reason = "You hold this button for every hotkey"};
    }
    const uint32_t all = hotkeyHold() | button;
    if (areAllHeld(openMenuButtons(), all)) {
        return {.name = "Opens the menu", .reason = "These buttons open the menu"};
    }
    if (areAllHeld(quickWheelButtons(), all)) {
        return {.name = "Quick wheel", .reason = "These buttons open the quick wheel"};
    }
    if (claimedWithR3 != 0 && areAllHeld(buttons::r3 | claimedWithR3, all)) {
        return {.name = "In use", .reason = "Another option of the menu uses these buttons"};
    }
    if (const UsedButtons *const other = otherUserOf(all)) {
        return {.name = Name{other->user}, .reason = other->reason};
    }
    return {};
}

bool canHold(uint32_t buttons) {
    return !areAllHeld(buttons, openMenuButtons()) && !areOthersInUse(buttons);
}

/* R3 alone is always left. */
void skipUsedHolds() {
    constexpr int32_t size = count(holds);
    const int32_t wanted = holdChoice;
    const bool isByPlayer = wanted != holdBefore;
    const int32_t step = isByPlayer && wanted == (holdBefore + size - 1) % size ? size - 1 : 1;
    for (int32_t i = 1; i < size && !canHold(holds[holdChoice].buttons); i++) {
        holdChoice = (holdChoice + step) % size;
    }
    if (holdChoice != wanted) {
        const char *const now = holdNames[holdChoice];
        showNotice(isByPlayer
                       ? Message("{1} does something else already", holdNames[wanted])
                       : Message("Hotkeys are with {1} now, as {2} does something else", now, holdNames[wanted]));
    }
    holdBefore = holdChoice;
}

uint32_t savedHotkeys() {
    uint32_t all = 0;
    for (int32_t i = 0; i < buttonCount && isInMenu(hotkeysFeature); i++) {
        all |= saved[i][0] != '\0' ? allButtons[i].button : 0;
    }
    return all;
}

uint32_t restingBefore;

/* A row stays saved while its button does something else. */
void tellWhichRest() {
    const uint32_t resting = savedHotkeys() & ~usedHotkeys();
    const uint32_t added = resting & ~restingBefore;
    restingBefore = resting;
    if (const int32_t size = __builtin_popcount(added); size > 1) {
        showNotice({"{1} hotkeys are paused, as their buttons do something else", size});
        return;
    }
    for (int32_t i = 0; i < buttonCount; i++) {
        if (added == allButtons[i].button) {
            showNotice({"{1} is paused. {2}", hotkeyText(i), MenuText{whyNoHotkey(i)}});
        }
    }
}

/* --- The pages ------------------------------------------------------------------------------- */

char pickTitle[80];
LabelRoom<64> pickLabel;
RowText pickText; /* in it */

void writePickTitle(TextWriter &out) {
    out.write("Hotkey: {1}", pickText);
}

RowPath picked; /* the row that gets a button, or empty when the player only looks at them */
RowCopy copies[buttonCount];

template <int32_t index> void showsRow(TextWriter &out) {
    const Rival rival = rivalOf(allButtons[index].button);
    const bool isSaved = saved[index][0] != '\0';
    if (isSaved && rival) {
        out.write("{1} (paused)", copies[index].text());
    } else if (isSaved || rival) {
        out.append(rival ? rival.name : copies[index].text());
    } else {
        out.write("Free");
    }
}

void choose(const Item &item);

template <int32_t index> const char *whyDisabled() {
    return whyNoHotkey(index);
}

template <int32_t index> constexpr Item rowFor() {
    return Info(allButtons[index].label, showsRow<index>)
        .onConfirm(choose)
        .disabledFor(whyDisabled<index>)
        .about("Hold the buttons of the first row, then press this one");
}

constexpr Item items[] = {
    Choice("Hold", holdChoice, Names::asTheyAre(holdNames))
        .onChange(skipUsedHolds)
        .about("The same for every hotkey; press R3 before L1 or L2, or the game uses those too"),
    Section("Then press"),
    rowFor<0>(),
    rowFor<1>(),
    rowFor<2>(),
    rowFor<3>(),
    rowFor<4>(),
    rowFor<5>(),
    rowFor<6>(),
    rowFor<7>(),
    rowFor<8>(),
    rowFor<9>(),
};
constexpr int32_t firstButton = 2; /* of `items` */
static_assert(count(items) == buttonCount + firstButton, "every button has a row");

void lookUpRows() {
    for (int32_t i = 0; i < buttonCount; i++) {
        if (const RowPath path = hotkeyPath(i)) {
            copies[i].update(path);
        }
    }
}

void takeOff(int32_t index) {
    setHotkey(index, {});
    showNotice({"{1} is free now", hotkeyText(index)});
}

void put(int32_t index, const RowPath &path) {
    setHotkey(index, path);
    showNotice({"Now on {1}", hotkeyText(index)});
    requestBack();
}

void askToChange(int32_t index) {
    static RowPath replacement; /* another program may open the page meanwhile, which forgets `picked` */
    const Message text = {"{1} uses {2} now.", hotkeyText(index), copies[index].text()};
    if (picked) {
        replacement = picked;
        ask("Replace this hotkey?", text, [index] { put(index, replacement); });
    } else {
        ask("Take this hotkey off?", text, [index] { takeOff(index); });
    }
}

/* `item` is one of `items`. */
void choose(const Item &item) {
    const auto index = static_cast<int32_t>(&item - items) - firstButton;
    const RowPath now = hotkeyPath(index);
    if (!picked && !now) {
        showNotice("Triangle on any row of the menu gives it a hotkey");
    } else if (now && now != picked) {
        askToChange(index);
    } else if (now) {
        takeOff(index);
    } else {
        put(index, picked);
    }
}

} // namespace

const List<const HotkeyButton> hotkeyButtons = allButtons;

const Feature hotkeysFeature = {.settings = settings};

Page hotkeysPage = {
    .title = "Hotkeys",
    .items = items,
    .opened =
        [](const Page & /*page*/) {
            picked = {};
            lookUpRows();
        },
    .hasFixedRows = true,
};

Page hotkeyPickPage = {
    .title = pickTitle,
    .items = items,
    .opened = [](const Page & /*page*/) { lookUpRows(); },
    .isWindow = true,
    .writeTitle = writePickTitle,
};

void pickHotkeyFor(const RowPath &path, RowText label) {
    picked = path;
    pickText = pickLabel.copy(label);
    TextWriter title(pickTitle);
    writePickTitle(title);
    requestPage(hotkeyPickPage);
}

RowPath hotkeyPath(int32_t index) {
    return RowPath(saved[index]);
}

int32_t findHotkey(const RowPath &path) {
    for (int32_t i = 0; path && i < buttonCount; i++) {
        if (hotkeyPath(i) == path) {
            return i;
        }
    }
    return none;
}

void setHotkey(int32_t index, const RowPath &path) {
    if (const int32_t before = findHotkey(path); before != none) {
        saved[before][0] = '\0';
    }
    TextWriter(saved[index]).append(path.text);
}

void offerHotkey(uint32_t button, const char *path) {
    for (int32_t i = 0; i < buttonCount; i++) {
        if (allButtons[i].button == button && !hotkeyPath(i)) {
            setHotkey(i, RowPath(path));
        }
    }
}

uint32_t hotkeyHold() {
    return isInMenu(hotkeysFeature) ? holds[holdChoice].buttons : 0;
}

RowText hotkeyText(int32_t index) {
    static LabelRoom<48> room;
    const HotkeyButton &last = allButtons[index];
    const bool isHeld = (hotkeyHold() & last.button) != 0;
    return room.write([&](TextWriter &out) {
        if (!isHeld) {
            out.append(holdNames[holdChoice], " + ");
        }
        out.append(MenuText{last.label});
    });
}

uint32_t hiddenHoldButton() {
    return isInMenu(hotkeysFeature) ? holds[holdChoice].hidden : 0;
}

uint32_t hotkeyGuard() {
    return hotkeyHold() != buttons::r3 ? hotkeyHold() : 0;
}

const char *whyNoHotkey(int32_t index) {
    return rivalOf(allButtons[index].button).reason;
}

uint32_t usedHotkeys() {
    uint32_t used = savedHotkeys();
    for (const HotkeyButton &each : allButtons) {
        if ((used & each.button) != 0 && rivalOf(each.button)) {
            used &= ~each.button;
        }
    }
    return used;
}

bool isHotkey(uint32_t buttons) {
    const uint32_t hold = hotkeyHold();
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const HotkeyButton &each : allButtons) {
        if (buttons == (hold | each.button) && (usedHotkeys() & each.button) != 0) {
            return true;
        }
    }
    return false;
}

void makeRoomForOthers(uint32_t claimed) {
    claimedWithR3 = claimed;
    skipUsedHolds();
    tellWhichRest();
}

void resetHotkeys() {
    claimedWithR3 = 0;
    holdBefore = holdChoice;
    restingBefore = savedHotkeys() & ~usedHotkeys();
}

RowPath pressedHotkey(const Input &input) {
    if (!areAllHeld(input.held, hotkeyHold())) {
        return {};
    }
    const uint32_t used = usedHotkeys();
    for (int32_t i = 0; i < buttonCount; i++) {
        if (input.isPressed(allButtons[i].button & used)) {
            return hotkeyPath(i);
        }
    }
    return {};
}

RowUse useHotkey(const RowPath &path) {
    const RowUse use = useRowAt(path);
    if (use.result == UsedRow::Gone) {
        showHelp(isGone(path) ? "The menu no longer has the row of this hotkey."
                              : "What this hotkey uses is not there now.");
    } else if (use.result == UsedRow::Unavailable) {
        showHelp("This does not work in this version of the game.");
    } else if (use.result == UsedRow::Changed) {
        showHelp([&use](TextWriter &out) { writeLabelAndValue(*use.item, out); });
    }
    return use;
}

} // namespace ol
