# Beyond the classes

`native.hpp`, `memory.hpp`, `offsets.hpp`

For what has no function yet, you can call the game yourself. A **native** is a function that the game made for its own
scripts. The offsets files give it a name: `ol::natives` has those of the base, and `menu::natives` yours.

```cpp
void holdStill() {
    natives::entityFreeze.call(Player::current(), true);
}

void writeHealth(TextWriter &out) {
    out.append(natives::entityHealth.call<int32_t>(Player::current()));
}

constexpr Item items[] = {
    Info("Health", writeHealth).needs(needs<natives::entityHealth>),
    Action("Hold still", holdStill).needs(needs<natives::entityFreeze>),
};
```

Give `call` the type of the result, if you want it. Wrong arguments can crash the game: [NATIVES.md](../NATIVES.md) says
what fits, and how to find a native. [OFFSETS.md](../OFFSETS.md) shows how to add a name.

## What an item needs

A game version may not have everything. Most classes have a list of what they use, such as `particleNeeds` or
`Player::moneyNeeds`. Give it to the menu item, and the item is grey in a version without it:
`.needs(needs<Player::moneyNeeds, natives::entityFreeze>)`. In other code, ask with `areKnown(needs<...>)`, or with
`isKnown()` for a single name.

## Memory

```cpp
bool isLoading() {
    return memory::read<int32_t>(addresses::loading.get()) != 0;
}
```

`memory::write<float>(address, value)` writes, and `memory::follow(address, 0x10, 0x280)` follows a chain of pointers.
Null and wild addresses are refused: reads give 0, and writes give false. An address that looks right but is no longer
in use still crashes the game, so read pointers again each time instead of keeping them.
