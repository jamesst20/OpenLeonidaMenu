# Person

`person.hpp`

People and animals. A `Person` is an [Entity](entity.md) that also has health to restore, clothes, weapons and a
vehicle, and that can do as you say.

```cpp
void helpMe(const Person &helper) {
    if (!helper) {
        showHelp("Nobody came.");
        return;
    }
    helper.inventory().giveWeapon(Weapon::Crowbar);
    helper.followPlayer();
}

void callHelp() {
    const Player player = Player::current();
    const PersonRequest request = {
        .model = player.model(), /* somebody who looks like the player */
        .position = player.position() + (player.forward() * 3.0F),
        .forward = player.forward() * -1.0F,
    };
    requestPerson(request, helpMe);
}

constexpr Item items[] = {
    Action("Call for help", callHelp).needs(needs<personNeeds, Person::followNeeds, Inventory::weaponNeeds>),
};
```

| | |
|---|---|
| `isAlive()`, `isAnimal()`, `isOut()` | `isOut` is false for people whom the game still prepares |
| `maxHealth()`, `setHealth(points)`, `heal()` | |
| `refillArmour()` | false when they wear none |
| `kill()`, `revive()` | |
| `inventory()` | weapons and items: see [inventory.md](inventory.md) |
| `clothes()`, `wear(outfit)` | see [clothes.md](clothes.md) |
| `vehicle()`, `enter(vehicle, seat)`, `setStaysInSeat(on)` | For the player, `enter` takes some frames and tries again until they sit. |
| `walkTo(place, pace)`, `attack(target)`, `stop()` | what they do next |
| `followPlayer()`, `stopFollowing()` | |
| `setAccuracy(percent)` | how often they hit something |

They need some time to begin with what you tell them, so do not repeat it in every frame. This tells everybody nearby
to come, once every two seconds:

```cpp
void come(const Entity &entity) {
    entity.asPerson().walkTo(Player::current().position(), Pace::Run);
}

const Feature crowdFeature = {
    .init =
        [] {
            Scheduler::every({.seconds = 2.0F}, [] { eachNear(EntityKind::Person, 30.0F, come); });
        },
};
```
