# Features and settings

`feature.hpp`, `settings.hpp`

A feature is anything that happens outside the pages. This one keeps the player's health full for as long as its switch
is on, and remembers the switch:

```cpp
bool alwaysHealthy;

void frame() {
    if (alwaysHealthy) {
        Player::current().heal();
    }
}

constexpr Setting settings[] = {
    {"example_always_healthy", alwaysHealthy, false},
};

const Feature healthFeature = {.settings = settings, .frame = frame};
```

List it in `features` in `menu/main.cpp`. Every field is optional:

| Field | When it runs |
|---|---|
| `settings` | its saved values |
| `init` | once, after the settings are loaded |
| `background` | every frame, also in loading screens |
| `frame` | every frame while the player is in control |
| `events` | when something happens, such as a death: see [events.md](events.md) |
| `render` | each time the game draws its HUD |
| `hudGone` | when the HUD went, with every object in it |

All but the last two run on the game's script thread, like the functions of menu items, and may call natives. The game
waits for them, so spread long work over several frames. The [Scheduler](scheduler.md) helps with that.

`render` and `hudGone` run on the render thread. They cannot call natives, but they can use `gfx.hpp`: see
[screen.md](screen.md).

Switching a feature off should give the game back as it was. For something that belongs to one person or vehicle, an
[`EntitySwitch`](entity.md) does this for you.

## Settings

A `Setting` ties a variable to a key in `settings.ini`.

```cpp
bool isOn;
int32_t speed;
int32_t mode;
uint32_t paint;
uint32_t favourites[10];

constexpr IntRange speedRange = {.min = 1, .max = 10, .step = 1, .initial = 3};
constexpr const char *modeNames[] = {"Slow", "Fast", nullptr};

constexpr Setting settings[] = {
    {"example_on", isOn, false},
    {"example_speed", speed, speedRange},
    {"example_mode", mode, modeNames, 0}, /* starts with the first name */
    {"example_paint", paint},             /* 0xRRGGBB, or noColor */
    {"example_favourites", favourites},   /* an array of ids */
};
```

The variable gets its initial or saved value before `init`, and is saved when the menu closes. What your feature changes
while the menu is closed is saved within some seconds. All features share the file, so start your keys with the name of
the feature.
