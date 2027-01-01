# The quick wheel

`quick_wheel.hpp`

Rows of the menu in a ring around the middle of the screen, to use one while playing. The player puts a row on it with
[Triangle](shortcuts.md) in the menu. **R3 + D-pad Left**, in either order, shows the ring for as long as the D-pad
button is held. The right stick points at a row, which stays chosen when the stick is let go of. Letting go of the D-pad
button uses it, and Circle closes the ring without using anything.

It has five pages with up to eight rows each. While the ring is on the screen, **L1** and **R1** go to the page before
and after, past those without rows. The number of the page is at the bottom of the middle, once a second page has rows.
Nothing is chosen on another page until the stick points at it. The next time, the ring opens on the page that was shown
last.

A menu has it when it lists the feature and links the page:

```cpp
constexpr Item items[] = {
    Submenu("Quick wheel", quickWheelPage),
};

const Page settingsPage = {.title = "Settings", .items = items};

const Feature *const features[] = {&quickWheelFeature};
```

The page picks the button that opens it together with R3, which skips what opens the menu. A button that a feature took
with `hideWhileHeld(buttons::r3, ...)` goes to that feature. The page also skips what
[something beside the menu](input.md#buttons-of-something-beside-the-menu) uses, and the
[hotkeys](shortcuts.md#which-buttons-go-first) that are held with R3 alone. `quickWheelButtons` tells which buttons the wheel has.

## Arranging it

"Arrange the wheel" on that page, and adding a row, show the ring in place of the menu:

| Button | What it does |
|---|---|
| Right stick, D-pad Up / Down | choose a row |
| D-pad Left / Right | moves it |
| Square | takes it off |
| L1 / R1 | the page before and after, also an empty one |
| Cross | done |

A new row comes on the page that was shown last. When that one is full, it comes on the next one with room. When all 40
places are taken, the player first chooses the row that the new one replaces, on any page.

The settings keep page 1 in `quick_wheel_rows`, as before there were pages, and the others in `quick_wheel_rows_2` to
`quick_wheel_rows_5`.

## What a row does there

The same as Cross does with it in the menu:

| Row | On the wheel |
|---|---|
| `Toggle`, `ToggleGroup` | switches it, and shows whether it is on |
| `Action`, or any row with `onConfirm` | does it |
| `Choice` | goes to the next one |
| `Submenu` | opens the menu on that page |

A row that the menu no longer has gets no slice. It can still be taken off while arranging.

## While it is on the screen

The game nearly stands still, also while the player arranges the wheel: it runs at [`World::slowest`](world.md#slow-motion).

`isQuickWheelOpen()` tells whether it is there. The game does not get the right stick, Circle, L1, R1, and the buttons
that opened the wheel. `padInput()` does not have them either, so no feature reacts to them.
