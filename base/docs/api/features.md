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
| `stop` | when another build takes the place of this one, in each frame until it returns true |
| `leaveHud` | after `stop`, to take your objects out of the HUD |

All but `render`, `hudGone` and `leaveHud` run on the game's script thread, like the functions of menu items, and may
call natives. The game waits for them, so spread long work over several frames. The [Scheduler](scheduler.md) helps with
that.

Those three run on the render thread. They cannot call natives, but they can use `gfx.hpp`: see
[screen.md](screen.md).

Switching a feature off should give the game back as it was. For something that belongs to one person or vehicle, an
[`EntitySwitch`](entity.md) does this for you.

## Making room for another build

A new build can be [sent while the game runs](../LOADER.md#sending-another-build). Then this one has to give the game
back as it was. Most features need nothing for that: without a `stop`, every saved switch that is off at first is switched
off, and `frame` runs for 60 more frames to undo what it did. The settings are saved before, so the new build starts with
the switch on.

Write a `stop` when that is not enough, such as for something that no saved switch stands for. The switches are then
yours to switch off, too:

```cpp
bool isHeld; /* by a row of the menu */

bool stop() {
    if (isHeld) {
        Player::current().setFrozen(false);
        isHeld = false;
    }
    return true;
}

const Feature holdFeature = {.stop = stop};
```

It is called again in the next frame when it returns false. Do that for something that takes a while, such as an outfit
that still loads. After 900 frames the menu goes anyway.

A feature that put objects of its own into the HUD takes them out in `leaveHud`, with `removeChild`, and calls `release()`
on everything that it holds. `hudGone` is not called then, as the HUD stays.

## Settings

A `Setting` ties a variable to a key in `settings.ini`.

```cpp
bool isOn;
int32_t speed;
int32_t mode;
uint32_t paint;
uint32_t lamp;
uint32_t favourites[10];

constexpr IntRange speedRange = {.min = 1, .max = 10, .step = 1, .initial = 3};
constexpr const char *modeNames[] = {"Slow", "Fast", nullptr};

constexpr Setting settings[] = {
    {"example_on", isOn, false},
    {"example_speed", speed, speedRange},
    {"example_mode", mode, modeNames, 0}, /* starts with the first name */
    {"example_paint", paint},             /* 0xRRGGBB, or noColor as at first */
    {"example_lamp", lamp, 0xFFD080},     /* always a color */
    {"example_favourites", favourites},   /* an array of ids */
};
```

The variable gets its initial or saved value before `init`. What the player changes in the menu is saved about a second
later, and what your feature changes while the menu is closed within some seconds. All features share the file, so start your keys with the name of
the feature.
