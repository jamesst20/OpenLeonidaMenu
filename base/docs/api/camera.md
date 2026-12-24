# The camera and rays

`camera.hpp`, `ray.hpp`

`cameraPosition()` is where the camera is, and `cameraForward()` where it looks. A ray follows a straight line and tells
what it meets. `cameraRay` does this from the camera, so it finds what the player looks at:

```cpp
void repairWhatILookAt() {
    RayEnd end;
    if (!cameraRay(100.0F, end) || !end.hit) {
        showHelp("Look at something closer.");
        return;
    }
    if (const Vehicle vehicle = end.entity.asVehicle()) {
        vehicle.repair();
    }
}

constexpr Item items[] = {
    Action("Repair what I look at", repairWhatILookAt).needs(needs<cameraRayNeeds, Vehicle::repairNeeds>),
};
```

`end.position` is where the way ends, and `end.entity` is empty when that is a wall or the ground. A ray does not meet
water: use `surfaceBelow` from [world.md](world.md) for that.

`castRay` goes from any place to any other, and you choose what it can meet:

```cpp
bool canSee(const Person &person) {
    const Player player = Player::current();
    RayEnd end;
    return castRay(player.position(), person.position(), RayKind::World, player, end) && !end.hit;
}
```
