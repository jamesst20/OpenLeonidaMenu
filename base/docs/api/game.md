# The game, numbers and places

`game.hpp`, `types.hpp`, `angle.hpp`, `random.hpp`

| | |
|---|---|
| `gameVersion()`, `gameTitle()` | such as `"01.003.001"` and `"PPSA01547"` |
| `isInPlay()` | whether the player is in control |
| `frameNumber()` | frames since the menu was loaded |
| `frameSeconds()` | how long the last frame took |
| `clockMicroseconds()` | the time since the game started |
| `cpuTemperature()`, `chipTemperature()`, `fanSpeed()` | what the console says about itself |

To do something every so many frames or seconds, use the [Scheduler](scheduler.md). `frameSeconds()` is for things that
move: what goes 5 metres in a second goes `5.0F * frameSeconds()` in this frame.

`version::menuName`, `version::menu` and `version::base` are the name and version of your menu, and the version of the
base.

## Places

A `Vec3` is a place, a direction or a speed. x goes to the east, y to the north and z up, in metres.

```cpp
void stepAside() {
    const Player player = Player::current();
    const Vec3 aside = player.right() * 2.0F;
    if (!player.moveBy(aside)) {
        showHelp("Something is in the way.");
    }
}

float distanceOnTheMap(const Vec3 &a, const Vec3 &b) {
    return (a - b).horizontalLength();
}
```

## Angles and chance

Angles are in radians. `90.0F * degree` is a quarter turn, and `headingOf(x, y)` is the game's heading for a direction.

```cpp
Vec3 onACircle(const Vec3 &middle, float angle, float radius) {
    return middle + (Vec3{.x = cos(angle), .y = sin(angle)} * radius);
}

Vec3 somewhereNear() {
    return randomAround(Player::current().position(), 5.0F, 20.0F);
}
```

`randomBelow(6)` is a whole number from 0 to 5, and `randomBetween(0.5F, 2.0F)` one with decimals.

## Lists

A `List` is a view of an array that is kept somewhere else. An array becomes one by itself. `count(array)` is the number
of elements in an array.
