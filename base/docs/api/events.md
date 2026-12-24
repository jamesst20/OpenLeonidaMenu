# Events

`events.hpp`

Events tell a feature that something happened, so it does not have to look in every frame. Fill in the ones you need:

```cpp
bool repairsCars = true;

constexpr Events events = {
    .playerDied = [] { showHelp("Better luck next time."); },
    .vehicleEntered =
        [](const Vehicle &vehicle) {
            if (repairsCars) {
                vehicle.repair();
            }
        },
    .wantedLevelChanged =
        [](int32_t stars, int32_t before) {
            if (stars > before) {
                showHelp("The police want you.");
            }
        },
};

const Feature exampleFeature = {.events = &events};
```

| Event | You get | When |
|---|---|---|
| `playStarted` | | the player can play: a game was loaded, or a loading screen is over |
| `playEnded` | | a loading screen begins |
| `playerDied` | | |
| `playerRevived` | | they are back after they died |
| `vehicleEntered` | the vehicle | they sit in it, as the driver or as a passenger |
| `vehicleLeft` | the vehicle | they are out of it, or it is gone |
| `weaponChanged` | the weapon, and the one before | they have something else in their hands |
| `wantedLevelChanged` | the stars, and those before | |
| `menuOpened`, `menuClosed` | | |

A function must take all that the event gives. Leave out the name of what you do not use:
`[](int32_t stars, int32_t /*before*/) { ... }`.

## Good to know

- Events run on the game's script thread, before the `frame` of all features. They may call natives.
- Outside of play, the player counts as on foot, with empty hands and without stars. So when play starts and the player
  sits in a car, you get `playStarted` and then `vehicleEntered`. When a loading screen begins, you get `vehicleLeft`
  and then `playEnded`. Each `vehicleEntered` has its `vehicleLeft`.
- The same happens when the menu is loaded in the middle of play.
- What no feature asks for costs nothing: the menu does not look it up.

A change that lasts for as long as the player drives is easy with two events:

```cpp
constexpr Events drivingEvents = {
    .vehicleEntered = [](const Vehicle &vehicle) { vehicle.startEngine(); },
    .vehicleLeft = [](const Vehicle &vehicle) { vehicle.letEngineStop(); },
};

const Feature engineFeature = {.events = &drivingEvents};
```

For a switch of the menu that belongs to the vehicle, use an [`EntitySwitch`](entity.md). It also follows the switch.
