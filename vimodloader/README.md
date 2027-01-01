# Mods for the PC version

[VIModLoader](https://github.com/flashierpeak/VIModLoader) by flashierpeak runs mods that were made for the PC version of the
game (ASI, Lua and VISE). It comes with the menu, as a program of its own that the menu starts.

## For players

1. Copy your mods to `/data/openleonida/vimodloader/mods` on the console, a folder for each. Mods on a USB drive work too,
   from the folder that VIModLoader's own guide names.
2. In the menu, turn on *Mods > Enable VIModLoader*. That also works while you play. The menu counts the seconds until
   the mods are there.
3. Each mod has a row there, with a switch and the settings that the mod shows. VI Emotes has a page of this menu instead, and
   its own settings are in *Original menu* there.

- A mod that you add later, or switch on or off, changes with the next start of the game.
- VIModLoader ends when you close the game. It starts again together with the menu.
- All it writes is in `/data/openleonida/vimodloader`: your mods, what they save, and `vimodloader.log`.
- Do not send another VIModLoader next to it. Restart the console before you change to one.
- When a mod closes the game, it is off at the next start, and a message names it. You can turn it on again in the menu.
- When the game closes early two times in a row and nobody knows why, the mods stay out once, so that you can turn one off.
- VI Emotes would open its wheel with the same buttons as the quick wheel of the menu, R3 + D-pad Left. So the menu gives it
  R3 + D-pad Down, unless you chose something else.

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
