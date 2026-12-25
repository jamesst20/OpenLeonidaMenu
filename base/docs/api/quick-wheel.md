# The quick wheel

`quick_wheel.hpp`

Up to eight rows of the menu in a ring around the middle of the screen, to use one while playing. The player puts a row
on it with **Triangle** in the menu, and takes it off the same way. **R3 + D-pad Left**, in either order, shows the ring
for as long as the D-pad button is held. The right stick points at a row, which stays chosen when the stick is let go of.
Letting go of the D-pad button uses it, and Circle closes the ring without using anything.

A menu has it when it lists the feature and links the page:

```cpp
constexpr Item items[] = {
    Submenu("Quick wheel", quickWheelPage),
};

const Page settingsPage = {.title = "Settings", .items = items};

const Feature *const features[] = {&quickWheelFeature};
```

The page has the rows on the wheel in their order, and picks the button that opens it together with R3. What opens the
menu goes first, and so does a button that a feature took with `hideWhileHeld(buttons::r3, ...)`: the page then tells the
player to choose another one.

## What can go on it

A row does there what Cross does with it in the menu:

| Row | On the wheel |
|---|---|
| `Toggle` | switches it, and shows whether it is on |
| `Action`, or any row with `onConfirm` | does it |
| `Choice` | goes to the next one |
| `Submenu` | opens the menu on that page |

Plain numbers, `Info` rows and headings cannot go on it. Neither can the rows of a page with an `opened` function, as they
may be others the next time. When such a page always has the same rows and `opened` only looks up their values, say so. The
wheel then calls `opened` before it shows a row of that page:

```cpp
int32_t hour;
constexpr IntRange hours = {.min = 0, .max = 23};

constexpr Item clockItems[] = {
    Number("Hour", hour, hours),
    Action("Set the clock", [] { World::setTime({.hour = hour, .minute = 0}); }),
};

const Page clockPage = {
    .title = "Clock",
    .items = clockItems,
    .opened = [](const Page & /*page*/) { hour = World::time().hour; },
    .hasFixedRows = true,
};
```

The wheel remembers the title of the page and the label of the row. After one of them was renamed, the row has no slice any
more until the player adds it again.

## While it is on the screen

`isQuickWheelOpen()` tells whether it is. The game goes on, but it does not get the right stick, Circle, and the buttons
that opened the wheel. `padInput()` does not have them either, so no feature reacts to them.
