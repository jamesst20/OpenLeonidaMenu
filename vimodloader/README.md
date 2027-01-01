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
- When the game closes early two times in a row, the mods stay out once, so that you can turn one off.
- VI Emotes would open its wheel with the same buttons as the quick wheel of the menu, R3 + D-pad Left. So the menu gives it
  R3 + D-pad Down, unless you chose something else.

## What is in this folder

| File | |
|---|---|
| `source/` | VIModLoader as its author published it, as a git submodule |
| `fixes/` | What mods still miss in it. Each one is for VIModLoader itself, and goes once its author has it |
| `openleonida.patch` | What we change in it for the menu, on top of the fixes |
| `build.sh`, `build.mk` | Build it, and pack it into our payload |

The fixes give mods the routes of the minimap, the menu of VISE for their settings, and the Windows functions for files with names in
plain text. GPS HUD needs all three.

`openleonida.patch` takes away what the menu does itself: its web page, its icon on the home screen, its row and picture in the pause menu,
and the messages that all is well. It adds the connection to the menu (`payload/link.h`), puts all files into the folder of the
menu, and ends the program with the game. In `port/pe` it completes two Windows functions, so that VISE finds the folder for the
settings pages of its mods and notices what the player changes on them.

To take a newer version, check it out in `source/`, and build. When a patch does not fit any more, the build says so: apply it with
`git apply --3way`, repair it, and write it again with `git diff`.

## Licence

VIModLoader is under the GPL-3.0, and so are all patches here. Its `LICENSE` and `THIRD-PARTY.md` are in `source/`, and have to
come along when you give a build away. The rest of the menu is under the MIT licence. The two are separate programs, which only send
each other messages.
