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
    "None",         "God mode",     "Full heal",   "No clip",       "Super run",      "Invisible",
    "First person", "Free cam",     "To waypoint", "To objective",  "Repair vehicle", "Flip upright",
    "Boost",        "Never wanted", "Clear stars", "Infinite ammo", "All mods off",   nullptr,
};
static_assert(count(names) == count(shortcuts) + 2, "one name for each shortcut");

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
            use(shortcuts[choices[i] - 1]);
        }
    }
}

constexpr Setting settings[] = {
    {"hotkey_up", choices[0], names, 0},     {"hotkey_down", choices[1], names, 0},
    {"hotkey_left", choices[2], names, 0},   {"hotkey_right", choices[3], names, 0},
    {"hotkey_cross", choices[4], names, 0},  {"hotkey_circle", choices[5], names, 0},
    {"hotkey_square", choices[6], names, 0}, {"hotkey_triangle", choices[7], names, 0},
};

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
};

} // namespace

const Feature hotkeysFeature = {.settings = settings, .frame = frame};

const Page hotkeysPage = {.title = "Hotkeys", .items = items};
