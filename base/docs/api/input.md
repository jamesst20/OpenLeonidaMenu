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
row that it can reset, nor Triangle in a menu where rows can be [added to something](shortcuts.md), nor L3 on
a row that a search found or on quick access. Your features do not see them either. The game keeps the sticks and all other buttons, but not the
left stick, L1, R1, Square and Triangle while the player [picks a color](pages.md#a-color-of-the-players-own).

`hideWhileHeld(buttons::r3, buttons::padUp)` keeps a button of your own from the game while another one is held.
`hideButtons(buttons::l1 | buttons::r1)` keeps buttons from the game in this frame, such as while they fly something.
A button that was hidden stays hidden until the player lets go of it; `returnButtons(buttons::l1)` gives it to the game
before that, such as when only a short press is yours.
`slowRightStick(0.5F)` lets the game see the right stick moved half as far in this frame, such as near something that
the player wants to look at. Small movements stay as they are. `pretendRightStick({.x = 60})` lets the game see the
stick there in this frame, wherever the player holds it.

`takeController()` gives you the whole controller for this frame, such as for a camera that flies while the player stays
where they are. The game sees nobody touch it, except for the Options button and `pretendRightStick`, and `padInput()` is
empty for your other features. It returns what is really held:

```cpp
void drift() {
    static Vec3 place = cameraPosition();
    const Input &input = takeController();
    place.x += static_cast<float>(input.leftStick.x) * 0.1F * frameSeconds();
    natives::sceneFocus.call(place, Vec3{});
}
```

## Buttons of something beside the menu

`keepButtonsFree` names buttons that a program beside the game uses when all of them are held, with its name and a reason for
the player. They can then no longer be chosen for the quick wheel or a hotkey:

```cpp
void tellAboutRadio() {
    constexpr UsedButtons used[] = {
        {.buttons = buttons::r3 | buttons::padDown, .user = "Radio", .reason = "The radio uses these buttons"},
    };
    keepButtonsFree(used);
}
```

The quick wheel stays on buttons that it has already, and a hotkey [makes room](shortcuts.md#which-buttons-go-first). A new list
takes the place of the last one, and has room for eight.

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
