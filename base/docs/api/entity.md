# Entity

`entity.hpp`

Anything in the world: a person, a vehicle or an object. [Person](person.md) and [Vehicle](vehicle.md) are entities
that can do more.

```cpp
void launch(const Entity &entity) {
    constexpr Vec3 up = {.z = 1.0F};
    if (entity.kind() == EntityKind::Vehicle && entity.isStreetLife()) {
        entity.push(up, 15.0F);
    }
}

void launchCars() {
    eachNear(EntityKind::Vehicle, 40.0F, launch);
}

constexpr Item items[] = {
    Action("Launch the cars", launchCars).needs(needs<nearbyNeeds, Entity::velocityNeeds>),
};
```

An `Entity` only remembers which one it means, so copy it freely and keep it as long as you like. `if (entity)` tells
whether it is still there. One that is gone ignores what you do to it, and answers with zeros.

| | |
|---|---|
| `kind()`, `model()`, `asPerson()`, `asVehicle()` | what it is |
| `position()`, `setPosition(place)`, `distanceTo(other)`, `height()` | where it is |
| `forward()`, `right()` | where it points |
| `moveBy(step)`, `canMoveBy(step)` | moves it, unless something is in the way |
| `velocity()`, `speed()`, `setVelocity(velocity)`, `push(direction, speed)`, `setSpin(...)` | how it moves |
| `health()`, `setInvincible(on)` | |
| `setFrozen(on)`, `setVisible(on)` | |
| `isStreetLife()`, `isFromMission()` | who made it |
| `remove()` | takes it out of the world |

## A switch that stays on

The game forgets some changes now and then, and the player gets into another car. An `EntitySwitch` repeats the change,
and undoes it on the last one:

```cpp
bool ghostCar;

EntitySwitch hidden(ghostCar, [](const Entity &vehicle, bool on) { vehicle.setVisible(!on); });

const Feature ghostFeature = {.frame = [] { hidden.update(Player::current().vehicle()); }};
```
