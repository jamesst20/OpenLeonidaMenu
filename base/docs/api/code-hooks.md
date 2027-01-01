# Hooks in the game's code

`code_hook.hpp`

Runs a routine of yours each time the game comes to a place in its code. It is for what no native and no variable of the
game can do, such as changing a value that the game works out anew in every frame.

```cpp
constexpr AddressId fallDamage = {}; /* yours is in the offsets of your menu: menu::addresses::fallDamage */

bool isFallHarmless;

const CodeHook fallHook(fallDamage, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, [](Registers & /*registers*/) {
    return isFallHarmless ? CodeHook::Next::Return : CodeHook::Next::GoOn;
});

void frame() {
    if (isFallHarmless) {
        fallHook.install();
    }
}

const Feature fallFeature = {.frame = frame};
```

- The bytes are the code that the game has at the place: whole instructions, 5 to 16 bytes together. The loader compares
  them first, and leaves the game alone when they differ. They run after your routine, at another address, so
  there may be no call or jump and nothing with `rip` among them. Nothing else in the function may jump into them.
- `Next::GoOn` goes on in the game, with the changes that you made to the `Registers`. `Next::Return` leaves the function
  at once, which only works at its very start.
- A hook stays until the game closes or another build takes over. Install it when its option is first switched on, and
  let the routine do nothing while the option is off.
- The routine runs in the middle of the game's work, on any of its threads. Read and write memory there, but do not call
  natives or other functions of the game.
- There is room for 16 hooks. `Music::lendPictures()` takes four of them.
