# The screen

`overlay.hpp`, `game.hpp`, `theme.hpp`, `gfx.hpp`

## A message

`showHelp` shows a text in the game's own help box. It knows codes such as `~b~` (blue), `~s~` (normal) and `~n~` (new
line). It returns false while the game cannot show one.

## Text on the screen

`showOverlayText` shows a line for one frame, so call it from `frame`:

```cpp
bool showSpeed;

void drawSpeed() {
    constexpr TextBox box = {.x = 1620.0F, .y = 1900.0F, .width = 600.0F, .height = 80.0F, .align = Align::Center};
    const Vehicle vehicle = Player::current().vehicle();
    if (!showSpeed || !vehicle) {
        return;
    }
    char number[16];
    TextWriter(number).append(static_cast<int32_t>(vehicle.speed() * 3.6F));
    const TextSpan spans[] = {
        {.text = number, .size = 60, .color = 0xFFFFFF},
        {.text = " km/h", .size = 30, .color = 0xB4B4B4},
    };
    showOverlayText(box, spans);
}

const Feature speedFeature = {.frame = drawSpeed};
```

Positions are on a stage of 3840 by 2160, on any TV. There is room for 16 lines.

## The look of the menu

`config` in `theme.hpp` is the look of the menu, which of its parts are shown, and the buttons that open it. Change it at
any time: the menu follows, and saves it.

```cpp
constexpr Item items[] = {
    Number("Size", config.theme.scale, layout::scale, "%"),
    Toggle("Pictures", config.theme.showsPictures),
    Action("Normal size and position", resetLayout),
};
```

## Drawing in the HUD

`gfx.hpp` makes shapes, texts and images in the HUD, and opens the ones of the game. It is not part of `ol.hpp`, because
it only works in a feature's `render` and `hudGone`. Read the rules in [RENDERING.md](../RENDERING.md) first.
