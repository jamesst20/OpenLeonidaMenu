# Weapons and items

`inventory.hpp`, `weapon.hpp`, `weapon_list.hpp`, `weapon_part.hpp`, `weapon_variant.hpp`

`Inventory` is what somebody carries. Get it with `person.inventory()`.

```cpp
void giveTools() {
    const Inventory inventory = Player::current().inventory();
    if (!inventory.hasWeapon(Weapon::Crowbar) && !inventory.giveWeapon(Weapon::Crowbar)) {
        showHelp("There is no room for a crowbar.");
    }
    inventory.giveItem(ItemId::Parachute);
}

constexpr Item items[] = {
    Action("Give tools", giveTools).needs(needs<Inventory::weaponNeeds, Inventory::itemNeeds>),
};
```

| | |
|---|---|
| `hasWeapon(weapon)`, `currentWeapon()` | `Weapon::None` for empty hands |
| `giveWeapon(weapon, amount)` | the amount is for what is thrown |
| `equip(weapon)` | takes it in the hands |
| `amountOf(item)`, `giveItem(item, amount)` | |
| `gun(weapon)` | to change its parts |

A weapon arrives some frames after `giveWeapon`. To take it in the hands, wait a moment:

```cpp
void giveAndHold() {
    const Player player = Player::current();
    player.inventory().giveWeapon(Weapon::Sledgehammer);
    Scheduler::later({.seconds = 1.0F}, [player] { player.inventory().equip(Weapon::Sledgehammer); });
}
```

## Names and pictures

`infoOf(Weapon::Crowbar)` has the name, kind and picture of a weapon, and `weaponsOf(WeaponKind::Pistol)` all of a kind.
`nameOf(info)` is the name in the player's language. Ask for it again instead of keeping it.

## Parts of guns

A `Gun` is one that somebody carries. This puts the first camo on the one in the player's hands:

```cpp
Task waiting;

void useNewParts() {
    const Inventory inventory = Player::current().inventory();
    if (inventory.gun(inventory.currentWeapon()).useParts()) {
        waiting.cancel();
    }
}

void addCamo() {
    static WeaponPart room[mostGunParts];
    const Inventory inventory = Player::current().inventory();
    const Gun gun = inventory.gun(inventory.currentWeapon());
    for (const WeaponPart &part : gun.fittingParts(room)) {
        if (part.slot == WeaponSlot::Camo && gun.fit(part)) {
            waiting.cancel();
            waiting = Scheduler::every({.frames = 1}, useNewParts);
            return;
        }
    }
}
```

A gun does not show its new parts until they are in use. They arrive some frames after `fit`, so call `useParts()` in
the frames that follow, until it returns true.

## Special weapons

A `WeaponVariant` is a weapon with a fixed look, such as the gun of a character. `weaponVariants(room)` gives all of
them, for a room of `mostWeaponVariants`, and `giveWeapon(variant)` gives one to somebody. The game keeps only one of
each weapon, so they must not have an ordinary one.
