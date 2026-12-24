# New vehicles, people and objects

`vehicle.hpp`, `person.hpp`, `prop.hpp`, `made.hpp`, `model.hpp`

The game has to load a model before it can make something from it. That takes some frames, so you ask for it and get it
later:

```cpp
void enterIt(const Vehicle &vehicle, VehicleResult result) {
    if (result == VehicleResult::Made) {
        Player::current().enter(vehicle);
    } else {
        showHelp("The game could not make it.");
    }
}

void spawnCar() {
    const Player player = Player::current();
    const VehicleRequest request = {
        .model = VehicleModel::Ambulance,
        .position = player.position() + (player.forward() * 6.0F),
        .forward = player.right(),
    };
    if (!requestVehicle(request, enterIt)) {
        showHelp("Wait for the last one to appear.");
    }
}

constexpr Item items[] = {
    Action("Spawn an ambulance", spawnCar).needs(needs<vehicleNeeds, Person::enterNeeds>),
};
```

| Ask with | You get | List for `needs` |
|---|---|---|
| `requestVehicle` | the vehicle, and why it did not work | `vehicleNeeds` |
| `requestPerson` | the person or animal, or an empty one | `personNeeds` |
| `requestProp` | the object, or an empty entity | `propNeeds` |

Each works on one at a time, and returns false while it is still busy.

`VehicleModel` has the names of all vehicles. `hashOf("name")` gives the model of a person or object whose name you
know. A `VehicleVariant` as the `look` gives a vehicle one of the game's ready-made looks instead of a random one.

## What the menu has made

```cpp
void removeAll() {
    for (const Entity &entity : madeEntities()) {
        entity.remove();
    }
}
```

`madeEntities()` lists everything that these functions made and that is still there, the oldest first.

## Models

`requestModel`, `isModelLoaded` and `releaseModel` are for when you call a native that needs a model itself. The three
functions above do this for you.
