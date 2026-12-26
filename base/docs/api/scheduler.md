# Scheduler

`scheduler.hpp`

Runs something later, or again and again.

```cpp
void explodeSoon() {
    const Vehicle vehicle = Player::current().lastVehicle();
    if (Scheduler::later({.seconds = 5.0F}, [vehicle] { vehicle.explode(); })) {
        showHelp("Run! It explodes in 5 seconds.");
    } else {
        showHelp("Too much is going on. Try again.");
    }
}
```

`later` runs it once, and `every` repeats it. Say how long to wait in frames or in seconds:

| | |
|---|---|
| `{.seconds = 5.0F}` | real seconds, also in slow motion |
| `{.frames = 30}` | frames, of which the game shows about 30 in a second |
| `{}` | the next frame |

## Stopping a task

Both give you a `Task`. Keep it to stop it. In an `if`, it tells whether the task is still going to run.

```cpp
bool fireworks;
Task show;

void launch() {
    constexpr Vec3 above = {.z = 30.0F};
    const Vec3 place = randomAround(Player::current().position(), 10.0F, 40.0F) + above;
    explodeByNobodyAt(place, ExplosionKind::Firework, 0.0F);
}

void switchFireworks() {
    show.cancel();
    if (fireworks) {
        show = Scheduler::every({.seconds = 0.5F}, launch);
    }
}

constexpr Item items[] = {
    Toggle("Fireworks", fireworks).onChange(switchFireworks).needs(needs<natives::explosion>),
};
```

`onChange` only runs when the user changes the switch. If the switch is also saved in the settings, call
`switchFireworks` from the feature's `init` too.

## What a task remembers

A lambda can take values along, such as `[vehicle]` or `[place, speed]`: up to 32 bytes, which is two entities or two
positions. The compiler says so when it is too much. Never use `[&]`: what it stands for is gone when the task runs.

## Good to know

- Tasks run on the game's script thread, just before the `frame` of all features. They may call natives.
- Time only passes while the player is in control. A loading screen stops it, and the tasks go on afterwards. To drop a
  task instead, cancel it in the event `playEnded`.
- What a task remembers may be gone when it runs. An `Entity` that is gone ignores what you do to it.
- Loading the menu again forgets all tasks. Start one that should always run in a feature's `init`.
- There is room for 32 tasks, for all features together. When it is full you get an empty task, and a line in the log.
- Tasks that are due in the same frame run in the order in which they were started.
