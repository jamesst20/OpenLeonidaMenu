# World

`world.hpp`

The time, the weather, and what is around the player.

```cpp
void makeScene() {
    World::setTime({.hour = 21, .minute = 30});
    World::setWeather(Weather::Thunderstorm);
}

void writeTime(TextWriter &out) {
    const TimeOfDay now = World::time();
    out.append(now.hour, now.minute < 10 ? ":0" : ":", now.minute);
}

constexpr Item items[] = {
    Info("Time", writeTime).needs(needs<World::timeNeeds>),
    Action("Stormy evening", makeScene).needs(needs<World::timeNeeds, World::weatherNeeds>),
    Action("Natural weather", World::resetWeather).needs(needs<World::weatherNeeds>),
};
```

| | |
|---|---|
| `World::time()`, `setTime(time)`, `addHours(hours)` | the clock of the game |
| `World::setMinuteLength(milliseconds)` | how fast the clock runs |
| `World::setWeather(weather)` | changes the sky, slowly, and keeps it like that |
| `World::setWeather(weather, false)` | the same, but the game may go on to other weather |
| `World::resetWeather()` | leaves the weather to the game |

The game sets the speed of its clock again now and then, so repeat that one:

```cpp
void stopClock() {
    World::setMinuteLength(World::endlessMinute);
}

const Feature stillFeature = {.init = [] { Scheduler::every({.seconds = 1.0F}, stopClock); }};
```

## What is nearby

`eachNear` visits the people, vehicles or objects within some metres of the player, without the player and their own
vehicle. The function cannot take values along, so what it collects goes in a `static` variable.

```cpp
void countPeople() {
    static int32_t people;
    people = 0;
    eachNear(EntityKind::Person, 30.0F, [](const Entity &entity) {
        if (entity.asPerson().isAlive()) {
            people++;
        }
    });
    char text[48];
    showHelp(TextWriter(text).append("People around you: ", people).text());
}
```

`EntityList` is the game's whole list of one kind. It gives the game's objects, which are only good for this frame:
`Entity::of(object)` makes an entity of one.

## Explosions

```cpp
void blowUpAhead() {
    const Player player = Player::current();
    const Vec3 place = player.position() + (player.forward() * 20.0F);
    explodeAt(place, ExplosionKind::Rocket, 1.0F);
}
```

`explodeAt` counts as done by the player. `explodeByNobodyAt` does not, so the police do not come. `knockOverAt` only
knocks people over. For a row where the user picks one, use `explosionNames` and `chosenExplosion`.

## The ground

```cpp
void putOnTheGround() {
    const Player player = Player::current();
    Vec3 place = player.position();
    float height = 0.0F;
    if (surfaceBelow(place, height)) {
        place.z = height + 1.0F;
        player.setPosition(place);
    }
}
```

`surfaceBelow` also finds the water. It returns false where the world is not loaded. `gravity` is what pulls everything
down, in metres per second for each second.

To place something in front of the player, use `alongGround`. It follows the ground, so that nothing ends up inside a
hill:

```cpp
void spawnAhead() {
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    const Vec3 way = player.forward().horizontal() * 6.0F;
    const VehicleRequest request = {
        .model = VehicleModel::Granger,
        .position = alongGround(player.position(), way) + above,
        .forward = player.forward(),
    };
    requestVehicle(request, [](const Vehicle & /*vehicle*/, VehicleResult /*result*/) {});
}
```

New people, vehicles and objects have a page of their own: [spawning.md](spawning.md).
