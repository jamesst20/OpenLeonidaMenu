# The controller and the keyboard

`input.hpp`, `keyboard.hpp`

`padInput()` is the controller in this frame.

```cpp
void jumpAhead() {
    const Vehicle vehicle = Player::current().vehicle();
    if (vehicle && padInput().isPressed(buttons::l3)) {
        vehicle.push({.z = 1.0F}, 8.0F);
    }
}

const Feature jumpFeature = {.frame = jumpAhead};
```

`isPressed` is true in the frame in which a button goes down, and `isHeld` for as long as it is down. The sticks go from
-128 to 127, and up and left are negative.

While the menu is open, the game does not see the D-pad, Cross and Circle, nor R3 when that searches, nor Square on a
row that it can reset, nor Triangle in a menu where rows can be [added to something](shortcuts.md). Your features do not see them
either. The game keeps the sticks and all other buttons.

`hideWhileHeld(buttons::r3, buttons::padUp)` keeps a button of your own from the game while another one is held.
`hideButtons(buttons::l1 | buttons::r1)` keeps buttons from the game in this frame, such as while they fly something.
`hideLeftStick()` does the same with the left stick, so the player does not walk or steer.
`slowRightStick(0.5F)` lets the game see the right stick moved half as far in this frame, such as near something that
the player wants to look at. Small movements stay as they are. `pretendRightStick({.x = 60})` lets the game see the
stick there in this frame, wherever the player holds it.

## Typing a text

`typeText` opens the console's keyboard, and calls you when the player confirms what they typed:

```cpp
char name[longestTyped * 3 + 1];

constexpr Item items[] = {
    Action("Type a name",
           [] { typeText("Name", name, [](const char *text) { TextWriter(name).append(text); }); })
        .needs(needs<typingNeeds>),
};
```
