# Offsets

Game addresses are in JSON files named after the game version: `base/offsets/01.003.001.json` for what
the base needs, `menu/offsets/01.003.001.json` for yours. The payload carries all versions, and the
loader picks the file by the title id and version of the running game. In a version without a file it
writes a line to the log and leaves the game alone.

## Adding one

One line in the file is enough. The next build makes the name available:

```json
{
  "natives": {
    "set_health": { "uid": "0x1234567890abcdef", "address": "0x7000000" }
  },
  "addresses": {
    "money": { "address": "0xb000000", "note": "of the local player" }
  },
  "values": {
    "ped_health": "0x280"
  }
}
```

| Group | In C++, for `menu/` | Use it with |
|---|---|---|
| `natives` | `menu::natives::setHealth` | `.call<Result>(arguments...)` |
| `addresses` | `menu::addresses::money` | `.get()`, then `memory::read`; `.function<Signature>()` for a function |
| `values` | `menu::values::pedHealth` | `.get()` |

Names from `base/offsets` are in `ol::natives` and so on. You can use those too.

- Addresses are as in a disassembler with the image at `image_base` (`0x400000`). The loader corrects
  them if the game is mapped elsewhere.
- Values are used as they are. They are for places in structures, sizes and ids.
- `note` is optional. An entry without one can be just the number.
- A native needs its `uid`, a constant in its code that is the same in every game version. The loader
  uses it to check the address before touching the game. See [NATIVES.md](NATIVES.md).

An entry may be missing from some versions of your files. The build says so, `isKnown()` returns false
there, and items that list it in `needs` are greyed out. The base files must all have the same entries.

## Supporting another game version

1. Copy the newest file in `base/offsets/` to one named after the version, and set `title_ids`.
2. Run `make natives EBOOT=<decrypted eboot.bin of that version>`. It prints the address of every named
   native, for `base/` and `menu/`.
3. Find the other addresses, by comparing the code around them in both versions. The notes and
   [HOOKS.md](HOOKS.md) say what each one is.
4. Do the same for `menu/offsets/`.
5. Load it on the console. The log shows whether the natives and the controller import are where the
   file says. Nothing is written to the game unless they are.

`PPSA01547` and `PPSA38500` have identical code in 01.003.001, so one file serves both. For 01.002.001
only `PPSA38500` was seen. `PPSA01547` is listed there too, because the loader checks the code before it
changes anything. If two titles ever differ within one version, they need separate files, which the
generator does not support yet.
