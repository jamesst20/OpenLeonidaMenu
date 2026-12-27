#include "misc/misc.hpp"
#include "self/self.hpp"
#include "settings/settings.hpp"
#include "teleport/teleport.hpp"
#include "vehicle/vehicle.hpp"
#include "wanted/wanted.hpp"
#include "weapon/weapon.hpp"

using namespace ol;

namespace {

/* What a button can do: the same as one of the rows. */
struct Shortcut {
    const char *name;
    const Page &page;
    const char *row;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of Shortcut
const Shortcut shortcuts[] = {
    {"God mode", selfPage, "God mode"},
    {"Full heal", selfPage, "Full heal"},
    {"No clip", movementPage, "No clip (L1/R1 down/up, L3 fast)"},
    {"Super run", movementPage, "Super run"},
    {"Invisible", stealthPage, "Invisible"},
    {"First person", playerCameraPage, "First person on foot"},
    {"Free cam", cameraPage, "Free cam (Square: land there)"},
    {"To waypoint", teleportPage, "Teleport to waypoint"},
    {"To objective", teleportPage, "Teleport to objective"},
    {"Repair vehicle", vehiclePage, "Repair vehicle"},
    {"Flip upright", vehiclePage, "Flip upright"},
    {"Boost", drivingPage, "Boost now"},
    {"Never wanted", wantedPage, "Never wanted"},
    {"Clear stars", wantedPage, "Clear wanted level"},
    {"Infinite ammo", weaponPage, "Infinite ammo"},
    {"All mods off", settingsPage, "Disable all mods"},
};
// NOLINTEND(modernize-use-designated-initializers)

/* The first one is for nothing, and the others are in the order of the shortcuts. */
constexpr const char *names[] = {
    "None",        "God mode",      "Full heal",    "No clip",        "Super run",    "Invisible", "First person",
    "Free cam",    "To waypoint",   "To objective", "Repair vehicle", "Flip upright", "Boost",     "Never wanted",
    "Clear stars", "Infinite ammo", "All mods off", "My own row",     nullptr,
};
static_assert(count(names) == count(shortcuts) + 3, "one name for each shortcut, and those for nothing and an own row");

constexpr int32_t ownRow = count(shortcuts) + 1;

struct Button {
    uint32_t button = 0;
    int32_t openLeft = -1; /* its place in openLeftNames */
};

constexpr Button hotkeyButtons[] = {
    {.button = buttons::padUp, .openLeft = 2},
    {.button = buttons::padDown, .openLeft = 3},
    {.button = buttons::padLeft, .openLeft = 1},
    {.button = buttons::padRight, .openLeft = 0},
    {.button = buttons::cross},
    {.button = buttons::circle},
    {.button = buttons::square},
    {.button = buttons::triangle},
};

/* Together with R3, the first of openRightNames. */
bool opensMenu(const Button &button) {
    return config.openRight == 0 && config.openLeft == button.openLeft;
}

int32_t choices[count(hotkeyButtons)];

/* --- Rows that the player picked ------------------------------------------------------------- */

uint32_t ownRows[count(hotkeyButtons) * 2]; /* a MenuRow for each button */
int32_t pickedFor;                          /* the button that gets the next one */

List<uint32_t> ownRowOf(int32_t button) {
    return {&ownRows[static_cast<size_t>(button) * 2], 2};
}

void keepPicked(const MenuRow &row) {
    row.write(ownRowOf(pickedFor));
    choices[pickedFor] = ownRow;
    char text[160];
    showHelp(TextWriter(text).append("This button does it now: ", labelOf(row)).text());
}

template <int32_t button> void pickOwn() {
    pickedFor = button;
    pickRow(keepPicked);
}

template <int32_t button> void writeOwn(TextWriter &out) {
    const MenuRow row = MenuRow::of(ownRowOf(button));
    const char *const label = labelOf(row);
    if (!row) {
        out.append("None");
    } else {
        out.append(label ? label : "No longer in the menu");
    }
}

void useOwn(int32_t button) {
    if (const MenuRow row = MenuRow::of(ownRowOf(button))) {
        useRow(row);
    } else {
        showHelp("Pick a row for this button first, on the page Hotkeys.");
    }
}

/* --- The shortcuts --------------------------------------------------------------------------- */

const Item *findRow(const Shortcut &shortcut) {
    for (const Item &item : shortcut.page.items) {
        if (sameText(item.label(), shortcut.row)) {
            return &item;
        }
    }
    return nullptr;
}

void use(const Shortcut &shortcut) {
    const Item *row = findRow(shortcut);
    if (!row) {
        showHelp("The menu no longer has this row.");
    } else if (!row->isAvailable()) {
        showHelp("This does not work in this version of the game.");
    } else if (row->kind() == ItemKind::Action) {
        row->action()(*row);
    } else if (row->kind() == ItemKind::Toggle) {
        row->toggle() = !row->toggle();
        row->changeFunction()(*row);
        char text[64];
        showHelp(TextWriter(text).append(shortcut.name, row->toggle() ? ": on" : ": off").text());
    }
}

/* The game has its own use for these buttons, such as the phone. */
void keepFromGame() {
    uint32_t used = 0;
    for (int32_t i = 0; i < count(hotkeyButtons); i++) {
        if (choices[i] != 0) {
            used |= hotkeyButtons[i].button;
        }
    }
    hideWhileHeld(buttons::r3, used);
}

void frame() {
    keepFromGame();
    const Input &input = padInput();
    if (isMenuOpen() || !input.isHeld(buttons::r3)) {
        return;
    }
    for (int32_t i = 0; i < count(hotkeyButtons); i++) {
        const Button &button = hotkeyButtons[i];
        if (choices[i] != 0 && input.isPressed(button.button) && !opensMenu(button)) {
            if (choices[i] == ownRow) {
                useOwn(i);
            } else {
                use(shortcuts[choices[i] - 1]);
            }
        }
    }
}

constexpr Setting settings[] = {
    {"hotkey_up", choices[0], names, 0},
    {"hotkey_down", choices[1], names, 0},
    {"hotkey_left", choices[2], names, 0},
    {"hotkey_right", choices[3], names, 0},
    {"hotkey_cross", choices[4], names, 0},
    {"hotkey_circle", choices[5], names, 0},
    {"hotkey_square", choices[6], names, 0},
    {"hotkey_triangle", choices[7], names, 0},
    {"hotkey_rows", ownRows},
};

template <int32_t button> constexpr Item ownItem(const char *label) {
    return Info(label, writeOwn<button>)
        .onConfirm(pickOwn<button>)
        .about("Then go to any row of the menu and press Cross on it; Cross on this page again stops it");
}

constexpr Item items[] = {
    Section("Hold R3 and press (not what opens the menu)"),
    Choice("D-pad Up", choices[0], names),
    Choice("D-pad Down", choices[1], names),
    Choice("D-pad Left", choices[2], names),
    Choice("D-pad Right", choices[3], names),
    Choice("Cross", choices[4], names),
    Choice("Circle", choices[5], names),
    Choice("Square", choices[6], names),
    Choice("Triangle", choices[7], names),
    Section("My own row: Cross picks any row of the menu"),
    ownItem<0>("Row for D-pad Up"),
    ownItem<1>("Row for D-pad Down"),
    ownItem<2>("Row for D-pad Left"),
    ownItem<3>("Row for D-pad Right"),
    ownItem<4>("Row for Cross"),
    ownItem<5>("Row for Circle"),
    ownItem<6>("Row for Square"),
    ownItem<7>("Row for Triangle"),
};

} // namespace

const Feature hotkeysFeature = {.settings = settings, .frame = frame};

const Page hotkeysPage = {.title = "Hotkeys", .items = items};
