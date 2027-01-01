#include "core/notice.hpp"
#include "core/shortcuts.hpp"
#include "ol/game.hpp"
#include "ol/question.hpp"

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

char saved[buttonCount][RowPath::capacity];

constexpr Setting settings[] = {
    {"hotkey_r1_up", saved[0]},       {"hotkey_r1_down", saved[1]},   {"hotkey_r1_left", saved[2]},
    {"hotkey_r1_right", saved[3]},    {"hotkey_r1_l1", saved[4]},     {"hotkey_r1_l2", saved[5]},
    {"hotkey_r1_cross", saved[6]},    {"hotkey_r1_circle", saved[7]}, {"hotkey_r1_square", saved[8]},
    {"hotkey_r1_triangle", saved[9]},
};
static_assert(count(settings) == buttonCount, "every button is saved");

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
    if (!RowPath(saved[index])) {
        out.write("Free");
    } else {
        out.append(copies[index].text());
    }
}

void choose(const Item &item);

constexpr const char *explanation = "Hold R3 and R1, in any order, and press the button";

template <int32_t index> constexpr Item rowFor() {
    return Info(allButtons[index].label, showsRow<index>).onConfirm(choose).about(explanation);
}

constexpr Item items[] = {
    Section("Hold R3 and R1, and press"),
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
static_assert(count(items) == buttonCount + 1, "every button has a row");

void lookUpRows() {
    for (int32_t i = 0; i < buttonCount; i++) {
        if (const RowPath path = hotkeyPath(i)) {
            copies[i].update(path);
        }
    }
}

void takeOff(int32_t index) {
    setHotkey(index, {});
    showNotice({"R3 + R1 + {1} is free now", MenuText{hotkeyButtons[index].label}});
}

void put(int32_t index, const RowPath &path) {
    setHotkey(index, path);
    showNotice({"Now on R3 + R1 + {1}", MenuText{hotkeyButtons[index].label}});
    requestBack();
}

void askToChange(int32_t index) {
    static RowPath replacement; /* another program may open the page meanwhile, which forgets `picked` */
    const Message text = {"R3 + R1 + {1} uses {2} now.", MenuText{hotkeyButtons[index].label}, copies[index].text()};
    if (picked) {
        replacement = picked;
        ask("Replace this hotkey?", text, [index] { put(index, replacement); });
    } else {
        ask("Take this hotkey off?", text, [index] { takeOff(index); });
    }
}

/* `item` is one of `items`, below the heading. */
void choose(const Item &item) {
    const auto index = static_cast<int32_t>(&item - items) - 1;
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
    return isInMenu(hotkeysFeature) ? buttons::r3 | buttons::r1 : 0;
}

uint32_t usedHotkeys() {
    uint32_t used = 0;
    for (int32_t i = 0; i < buttonCount && isInMenu(hotkeysFeature); i++) {
        used |= saved[i][0] != '\0' ? allButtons[i].button : 0;
    }
    return used;
}

RowPath pressedHotkey(const Input &input) {
    const uint32_t hold = hotkeyHold();
    if (hold == 0 || (input.held & hold) != hold) {
        return {};
    }
    for (int32_t i = 0; i < buttonCount; i++) {
        if (saved[i][0] != '\0' && input.isPressed(allButtons[i].button)) {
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
