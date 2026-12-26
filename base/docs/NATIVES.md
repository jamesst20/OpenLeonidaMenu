# Natives

A native is a game function made for the game's scripts: get the player's position, start an animation.
This page is about 01.003.001, which has 6,834 of them. Facts marked *guess* were not confirmed in the
running game.

## Calling one

A handler is `void handler(ctx *)`. `NativeId::call` in `native.hpp` builds the context:

| Offset | | |
|---|---|---|
| `+0x00` | `args` | slots of 8 bytes |
| `+0x08` | `ret` | the result, at least 16 bytes, zeroed before the call |
| `+0x10` | `arg_count` | handlers only check that it is not negative |

With a negative count the handler writes its uid over the first argument and then runs anyway, so never
pass one.

| Kind | Slots | Give it a |
|---|---|---|
| integer, enum, hash | 1 | `int32_t`, `uint32_t` or another whole number |
| bool | 1 | `bool` |
| float | 1, in the low 4 bytes | `float`, never `double` |
| string or pointer to a result | 1 | a pointer |
| entity or script handle | 2 | an `Entity`, `Person` or `Vehicle`, or a `Handle` |
| vector | 2, packed as x, y, z, w | `Vec3` |

```cpp
const auto health = natives::entityHealth.call<int32_t>(Player::current());
```

Some natives take x, y and z as three floats instead of a vector. The handler shows which: one that
loads 16 bytes from `args` wants a vector.

Almost every native takes one global lock, which the same thread may take again. Calling natives from
another native, as the frame hook does, is therefore fine. The lock does not make game data safe to
use from other threads. Natives that work on "the current script" see whichever script the hook
interrupted, and entities made that way may be removed when that script ends.

## Finding one

The game has no table from native to handler, and no names. What identifies a native is its **uid**: the
64-bit constant its error path writes. It is different for each native and the same in every version;
all 6,827 natives of 01.002.001 are in 01.003.001 with the same uid.

```
83 7f 10 00            cmp dword [rdi+0x10], 0
78 xx                  js  error
...
error:
48 8b 07               mov rax, [rdi]
48 b9 <uid>            movabs rcx, uid
48 89 08               mov [rax], rcx
```

Two commands help. Both need a decrypted `eboot.bin`:

- `make natives EBOOT=...` prints the address of each native named in the offsets files. Use it for a
  new game version.
- `make native-shapes EBOOT=...` writes `build/native_shapes.json`: for every native, by uid, which
  arguments it reads and whether as floats, what it returns, and which global data it touches. Use it to
  make a short list, then read the handlers and try them in the game. The argument count can be too
  high.

Natives that touch the same global usually belong together. `0xdff8000`, the local player, is one:

| Address | uid | Shape | |
|---|---|---|---|
| `0x6f98eb0` | `0x6471f11ff69d8a77` | returns a handle | the player, `playerHandle` |
| `0x70bab40` | `0x4696a1e656b0c1f5` | returns a handle | the vehicle the player used last |
| `0x7030d80` | `0x43d5f41aed047ff0` | 4 arguments, 3 of them floats | *guess*: move the player |
| `0x6f9ac50` | | returns a flag | *guess*: whether the player may shoot |

## Drawing

Two natives draw in a list of 400 entries that the game empties every frame:

| Address | uid | Arguments |
|---|---|---|
| `0x6ea1140` | `0xc55c0c33d58cec75` | anchor, 5 floats, r, g, b, a: a rectangle |
| `0x6ea6090` | `0x8d4db9b0a2ce7065` | dictionary, texture, center x and y, width, height, angle, r, g, b, a, then left, top, right and bottom of the part to show, 0 to 1 |

The game's text natives do not show anything when called from the menu's hook. Use `showOverlayText`.
