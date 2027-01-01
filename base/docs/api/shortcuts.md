# Rows at hand

`shortcuts.hpp`, `quick_wheel.hpp`

**Triangle** on a row opens "Add to", a [window](pages.md#a-window) in the middle of the screen. There the player puts
the row somewhere else too, and takes it off again:

| | What it is | Feature | Page |
|---|---|---|---|
| Quick access | One page with rows from anywhere, which work there as in their own place | `quickAccessFeature` | `quickAccessPage` |
| Hotkey | **R3 + R1** held, or what the player [chose instead](#which-buttons-go-first), and one more button, while the menu is closed | `hotkeysFeature` | `hotkeysPage` |
| [Quick wheel](quick-wheel.md) | A ring with five pages of eight rows | `quickWheelFeature` | `quickWheelPage` |
| Pin to top | The row comes first on its own page | `pinsFeature` | |

A menu has those whose features it lists. "Add to" leaves out the others:

```cpp
constexpr Item items[] = {
    Submenu("Quick access", quickAccessPage),
    Submenu("Hotkeys", hotkeysPage),
    Submenu("Quick wheel", quickWheelPage),
};

const Page firstPage = {.title = "Main Menu", .items = items};

const Feature *const features[] = {&quickAccessFeature, &hotkeysFeature, &quickWheelFeature, &pinsFeature};
```

## The page "Quick access"

It has up to three parts. One without rows is left out, and an empty page tells the player how to add rows.

| Heading | Rows |
|---|---|
| None | Those that the player added |
| On now | What is on, to switch it off. The menu tells which rows those are |
| Used last | The last 8 options that the player used, the latest first |

The rows of all three work as in their own place. "On now" and "Used last" get their new rows when the page is opened
again, so nothing moves while the player is on it.

**On now** is empty until a feature of yours calls `showActiveRows` from its `init`. A switch that is on may only be about
how the menu works, so your function picks the rows:

```cpp
bool godMode;

const Item playerItems[] = {Toggle("God mode", godMode)};
const Page playerPage = {.title = "Player", .items = playerItems};

void addActiveRows(AddActiveRow add) {
    if (godMode) {
        add(playerPage, playerItems[0]);
    }
}

const Feature playerFeature = {.init = [] { showActiveRows(addActiveRows); }};
```

A row that is on several pages is only listed once.

**Used last** needs nothing from you. It counts what the player does on the pages, with a hotkey, on the wheel and after a
search:

| Row | Counts |
|---|---|
| Action, or any row with `onConfirm` | when it is pressed. One that [asks first](screen.md#a-question-before-something-bad) counts after Yes |
| `Toggle`, `ToggleGroup` | when it is switched |
| `Number`, `Decimal`, `Choice` | when the player leaves the row with another value than before. With a hotkey or on the wheel, at once |

A page that was only opened does not count, nor do the settings of hotkeys and the wheel, a row that
[cannot be added](#what-can-be-added), and what [other programs](../HTTP_API.md) do.

## What can be added

| Row | Quick access, pins | Hotkey, wheel |
|---|---|---|
| `Toggle`, `ToggleGroup`, `Action`, `Choice`, `Submenu`, or any row with `onConfirm` | yes | yes |
| `Number`, `Decimal` | yes | no |
| `Info` and headings | no | no |

The page needs the same rows each time. One without `opened` has them. One with it says so:

- `.hasFixedRows = true` when `opened` only looks up values
- `.keepsRows = true` when it fills the page, such as from a catalog

Without either, as for people nearby, the player is told that its rows cannot be added.

## A row for what is chosen now

Some rows use what is chosen on their page, such as "Wear outfit" for the outfit of the slot above it. On the wheel it
would wear another one whenever the player chooses another slot. Give each slot a row of its own, on a page with
`hasFixedRows`, and tell with `addedAs` which one the player gets:

```cpp
int32_t slot;

void writeSlotRow(TextWriter &out) {
    out.append("all_outfits/slot_", slot);
}

const Item wearItem = Action("Wear outfit", [] { showHelp("Dressed."); }).addedAs(writeSlotRow);
```

The label of a row on such a page may change, such as when the player names the slot. The wheel and the others show the
new one.

## How a row is found again

By the names of the rows that lead to it, such as `player/god_mode`. [Other programs](../HTTP_API.md#how-rows-are-found)
use the same ones. A row that got another label or moved to another page is gone, unless it keeps its name with
`Item::id`. The menu takes such a row off everything when it starts, and the player can add it again.

## Starting with some rows

Call these from the `init` of a feature of yours:

```cpp
void init() {
    constexpr const char *rows[] = {"player/god_mode", "player/full_heal"};
    startQuickAccessWith(rows); /* only the first time, so that rows the player took off stay away */
    offerHotkey(buttons::padUp, "player/god_mode"); /* only when the button is free */
}
```

## Which buttons go first

The first row of the page "Hotkeys" has what is held for all of them: R3 + R1, R3 + L1, R3 + L2, or R3 alone.

While two buttons are held, neither the menu nor the wheel opens, so a hotkey may use the same direction button as they do.
With R3 alone that cannot be, so each button belongs to the first one here that wants it:

1. what opens the menu
2. what opens the quick wheel
3. what a feature took with `hideWhileHeld(buttons::r3, ...)`, and what `keepButtonsFree` names
4. a hotkey

A hotkey whose button something else has is paused: its row is disabled and says why, and it works again once the button is
free. The same goes for the button that is held, such as L2 with R3 + L2. The player gets a message when that happens. The
quick wheel passes over hotkeys when the player picks another button for it. When the menu opens with the buttons that are held
for hotkeys, or something beside the menu has them, the hotkeys go on to the next choice.

`isHotkey(buttons::r3 | buttons::padUp)` tells whether a hotkey has exactly these buttons now.

What the game gets, while hotkeys are in use:

| | |
|---|---|
| The button of a hotkey, pressed while the others are held | nobody but the hotkey, also none of your features |
| L1 or L2, pressed after R3, when it is held for hotkeys | the same, so the game does not open its weapon wheel or aim |
| A button that was down before | the game, until it is let go of. Who aims already goes on |
| All others | the game |

While all buttons of `keepButtonsFree` are held that belong together, hotkeys wait, as a wheel of another program may use more
buttons then.
