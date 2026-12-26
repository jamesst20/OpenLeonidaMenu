# Vehicle

`vehicle.hpp`, `vehicle_part.hpp`, `vehicle_list.hpp`, `vehicle_model.hpp`

Cars, boats, aircraft and trailers. A `Vehicle` is an [Entity](entity.md) that also has seats, an engine, fuel and
parts.

```cpp
void makeLikeNew() {
    if (const Vehicle vehicle = Player::current().lastVehicle()) {
        vehicle.repair();
        vehicle.wash();
        vehicle.setFuel(1.0F);
        vehicle.putOnGround();
    } else {
        showHelp("You have not used a vehicle yet.");
    }
}

constexpr Item items[] = {
    Action("Like new", makeLikeNew).needs(needs<Vehicle::repairNeeds, natives::vehicleWash, natives::vehicleSetFuel>),
};
```

| | |
|---|---|
| `seatCount()`, `insideSeatCount()`, `isSeatFree(seat)` | `seats::driver`, `seats::passenger`, then 1, 2 and so on |
| `repair()`, `repairEngine()`, `wash()`, `explode()` | |
| `startEngine()`, `letEngineStop()`, `setFuel(amount)` | |
| `putOnGround()` | on its wheels |
| `partIn(slot)`, `parts(room)`, `fittingParts(room)` | what it wears, and what it can wear |
| `fit(part)`, `takeOff(slot)`, `wear(parts)` | |

To make a new one, see [spawning.md](spawning.md).

## Parts

A `VehiclePart` is an engine, a bumper or a livery, for example, and `PartSlot` is where it goes. The lists are long,
so you give the room for them. This puts the first spoiler that fits on a car:

```cpp
void addSpoiler() {
    static VehiclePart room[mostFittingParts];
    const Vehicle vehicle = Player::current().vehicle();
    for (const VehiclePart &part : vehicle.fittingParts(room)) {
        if (part.slot == PartSlot::Spoiler) {
            vehicle.fit(part);
            return;
        }
    }
    showHelp("No spoiler fits on this one.");
}
```

`nameOf(part)` is its name in the player's language, or `nullptr` for the many parts without one. `part.id` is a number
that you can save in the settings, and `partOf(id)` gives the part again.

## Names and pictures

`vehicle_list.hpp` has what a menu shows about each vehicle.

```cpp
void logBoats() {
    for (const VehicleInfo &info : vehiclesOf(VehicleKind::Boat)) {
        log(nameOf(info));
    }
}

void writeVehicle(TextWriter &out) {
    const uint64_t model = Player::current().vehicle().model();
    const VehicleInfo *info = infoOf(static_cast<VehicleModel>(model));
    out.append(info ? nameOf(*info) : "-");
}

constexpr Item infoItems[] = {Info("Vehicle", writeVehicle)};
```

`nameOf(info)` is the name in the player's language, or the English one when the game has not loaded its own. It can
change while the game runs, so ask for it again instead of keeping it.
