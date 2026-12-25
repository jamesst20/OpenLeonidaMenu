# OpenLeonidaMenu

An open-source base for making your own in-game menu for **Miami Simulator 6** story mode on a jailbroken PS5.
It loads into the running game, draws a menu with the game's own fonts and icons, and gives you a
small C++ API for pages, game memory, natives, on-screen text and saved settings.

![The main menu, the settings and the layout page of the base](base/docs/images/menu.png)

- **Supported:** `PPSA01547` and `PPSA38500`, game versions `01.002.001` and `01.003.001`.
  On firmware where the game hides its code, such as 14.40 and 14.42, kstuff has to be loaded, and a few options
  [do nothing](base/docs/FIRMWARE.md).
- **License:** MIT, see `LICENSE`.

> For your own console and game, in single player only. Back up your story save first.

## Two parts

| Folder | What it is |
|---|---|
| `base/` | Loading, drawing, controls, the API, offsets and tests. A fork leaves this alone, so it can take updates without conflicts. |
| `menu/` | The menu itself: name, version, pages, features, colors, images. A fork changes anything here. |

To make your own menu, start with [base/docs/FORKING.md](base/docs/FORKING.md).

## Demo

This branch has only the few pages every menu needs. For a complete menu made with it, see the
[`leonida-menu`](https://github.com/jamesst20/OpenLeonidaMenu/tree/leonida-menu) branch: vehicles, weapons,
teleports, weather, bodyguards and much more. It is a good place to look for examples.

## Build

You need `clang`, `ld.lld`, `llvm-objcopy` and `llvm-nm` (LLVM), Python 3.9 or newer, and for the
payload the PS5 payload SDK in `/opt/ps5-payload-sdk` or wherever `PS5_PAYLOAD_SDK` points.

```sh
make                              # build/openleonida.elf, with debug information
make release                      # a build to give away, in build/release/
make deploy PS5_HOST=<address>    # build it and send it to the console, port 9021
make test                         # run the tests on your computer
make check                        # everything that must pass before a commit
make help                         # the other commands
```

On macOS, put Homebrew's LLVM on the path first: `export PATH="$PATH:/opt/homebrew/opt/llvm/bin"`.
`make check` also needs `clang-format`, `clang-tidy` and `ruff`.

You can send the payload before starting the game or while playing. A notification shows that it is
running. It waits for story mode, then the game shows which buttons open the menu: **R3 + D-pad Right**
unless changed in the settings. The log and settings are in `/data/openleonida/` on the console.

## More

- [FORKING.md](base/docs/FORKING.md): make your own menu, with an example, and keep it up to date
- [API.md](base/docs/API.md): what a page or feature can use
- [OFFSETS.md](base/docs/OFFSETS.md): game addresses, and supporting another game version
- [LOADER.md](base/docs/LOADER.md): how the menu gets into the game
- [FIRMWARE.md](base/docs/FIRMWARE.md): how it does on newer firmware, also in [Turkish](base/docs/FIRMWARE.tr.md)
- [RENDERING.md](base/docs/RENDERING.md): how it is drawn
- [NATIVES.md](base/docs/NATIVES.md) and [HOOKS.md](base/docs/HOOKS.md): facts about the game
