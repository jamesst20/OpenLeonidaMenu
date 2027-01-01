# Mods for the PC version

[VIModLoader](https://github.com/flashierpeak/VIModLoader) by flashierpeak runs mods that were made for the PC version of the
game (ASI, Lua and VISE). It comes with the menu, as a program of its own that the menu starts.

**Want to play with mods?** [MODS.md](../menu/docs/MODS.md) says how to install them, and which ones we tested. This page is for developers.

## What is in this folder

| File | |
|---|---|
| `source/` | VIModLoader as its author published it, as a git submodule |
| `openleonida.patch` | What we change in it for the menu |
| `fixes/` | Only there when mods miss something in it: a patch for each topic, which goes once VIModLoader has it |
| `build.sh`, `build.mk` | Build it, and pack it into our payload |

`openleonida.patch` takes away what the menu does itself: its web page, its icon on the home screen, its row and picture in the pause menu,
the messages that all is well, and those that name the buttons for a key of the keyboard, which are in `vimodloader.log`. It adds the
connection to the menu (`payload/link.h`), puts all files into the folder of the menu, and ends the program with the game. After two
early ends it keeps the mods out once, where VIModLoader only warns. In `port/pe` it lets mods notice a change in a folder that they
watch: VISE hears that way what the player sets on the pages of its mods.

To take a newer version, check it out in `source/`, and build. When a patch does not fit any more, the build says so: apply it with
`git apply --3way`, repair it, and write it again with `git diff`.

## Licence

VIModLoader is under the GPL-3.0, and so are all patches here. Its `LICENSE` and `THIRD-PARTY.md` are in `source/`, and have to
come along when you give a build away. The rest of the menu is under the MIT licence. The two are separate programs, which only send
each other messages.
