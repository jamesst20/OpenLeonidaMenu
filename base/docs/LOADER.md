# Loader

The payload is a small program that runs beside the game. It puts the menu's code, the *core*, into the
game, and stays until the game closes to keep the log and the settings file, and to read songs.

```
  loader (its own process)                  game
  ------------------------                  -----------------------------
  picks the offsets, checks them            core and its table of addresses
  maps memory, copies the core    ------>   header and footer images
  points three slots at the core            the core's trampolines
  saves log lines and settings    <------   shared block
```

The core runs inside the game, so a native call or a memory read is an ordinary call or read.

Newer systems (seen on 14.42) let nobody read or change the game's code, and refuse the usual writes from outside while
the game runs. Attaching as a debugger does allow writes, but it breaks the loading of the game: afterwards the map, the
pause menu, cars and far places do not load any more, even when nothing is left in the game. So the loader **never
attaches**, and the game never stands still:

1. It writes a small routine to the last 256 bytes of the game's data, which nothing uses, and lets that data run for a
   moment. This is the only time that memory is both writable and executable.
2. It points the controller slot at the routine. The next time the game reads the controller, its own thread asks the
   system for the menu's memory, fills it, and makes the part for the code read-only.
3. It puts the slot, the room and the protection back, and waits until no thread is in the routine.
4. It writes the menu to the new memory, makes its code executable, and changes the three slots.

Writes go to the place that the game's page tables give for an address (`direct_memory.cpp`), and only to pages of the
game's data or of the new memory that are there. Before the first one, the pages of the slots must look the same that way
and through the system. Each part is compared before it is written, and read back after. The game's code is never changed.

## What happens, in order

| Step | File | |
|---|---|---|
| Wait for the game | `wait.cpp` | Up to two minutes for it to start, then a minute for its modules to load. A lock file stops a second loader. |
| Pick the offsets | `game.cpp`, `builds.cpp` | By title id and the version in the game's `param.json`. If that cannot be read, by which file fits the code. |
| Check them | `game.cpp`, `verify.cpp` | Every native has its uid at its address, and the controller import looks as expected. Where the code cannot be read: three known routines are in their slots, and natives without an address stay grey. Only reads. |
| Wait for story mode | `wait.cpp`, `story.cpp` | The player exists, the HUD is loaded and frames advance. Loading earlier can leave a black screen. |
| Put the menu in | `map.cpp`, `direct_memory.cpp`, `stub.cpp` | As above. If a step fails, the slots are put back; new memory stays until the game ends. |
| Stay | `main.cpp` | Copies new log lines and saved settings to `/data/<id>/`. |

## Notifications

The loader has no window, so it uses notifications of the console, from `notify` in `log.cpp`. The first one shows that it is
running: *Waiting 2 minutes for the game to start*, or *Game found* when the game is there. After that it only
speaks up when it stops, with the reason. In story mode the menu itself shows which buttons open it.

## The three hooks

| Hook | Place | Calls |
|---|---|---|
| Controller | import slot of `scePadReadState` | `ol_core_controller`: hides from the game what the menu uses, presses the buttons that a feature asks for, writes the right stick, and runs `ol_core_tick` with the script lock |
| Render | `Acquire` in the render context's vtable | `ol_core_render` |
| Image | `LoadProtocolImage` in the ImageCreator's vtable | `ol_core_image` |

The slots are pointers in the game's data. The core starts by itself on the first hooked call. Several calls can come per
frame, so the tick compares the game's frame number.

The game goes on reading the controller in its pause menu, where its scripts stand still. So the core looks at five values
(`paused_a` to `paused_e` in the offsets) and does not tick while all of them are set. Some are
also set while the world loads. The log has a line each time the menu stops or goes on for this.

The core still has the sound hook, music and [`CodeHook`](api/code-hooks.md), but the loader does not serve them any more:
songs need writes while the game runs, and code hooks need changes to its code. The temperatures are asked for once, and
given up when the system refuses the write.

## When the menu appears

The HUD is already on during the flyover after the loading screen. `base/core/src/play.cpp` tells it from
real play with three game variables. A typical start:

| Seconds | On screen | `loading` | `focus` | `warp` |
|---|---|---|---|---|
| 6 | intro and loading art | 2 | 0, then 2 | changes |
| 32 | flyover with a tip box | 0 | 2 | 0 |
| 40 | black | 0 | 0 | 2, then 3 |
| 41 | the player, in control | 0 | 0 | 0 |

Play starts when all three have been zero for 30 frames. Scripts also use `focus` and `warp` during
play, so after that only a loading screen or a missing player ends it.

## The shared block

`SharedBlock` in `base/core/include/core/shared.hpp`. The core writes log lines into a ring of 8, and the
settings text between two steps of a counter, so the loader can tell a finished save from one in
progress. While the game closes, its memory reads as zeros; the loader checks that a save is whole
before it replaces the file.

## Music (not served by this loader)

`MusicBox` in `base/core/include/core/music_box.hpp` is the part of the shared block for songs. Each field is written by
one side only.

- The core writes which song it wants. The loader opens the file, and writes its sound into a ring for about 170 ms, at
  the 48 kHz of the game. It looks every 10 ms while a song plays.
- The core takes 256 frames from the ring each time the game makes sound, and says how far it is. When the station is
  not heard, nothing is taken and the song waits.
- `song.cpp` reads the files. To support another kind, add a `SongDecoder` for it to the list `kinds`.
- `base/third_party/` has the decoders for MP3, FLAC and Ogg Vorbis. They are not our code, are in the public domain,
  and stay as they came.

## Memory

The game has 3.4 to 4 MB left for the menu, depending on its version, and an allocation above that fails. The core with
all its arrays, the two images and the shared block have to fit; `base/loader/src/map.cpp` checks it when the menu is
built. The images get 256 colours each, which `base/tools/embed_images.py` chooses.

## When it does not work

Read `/data/<id>/loader.log`. The first line has the versions of the menu and the base, the next ones
the game version and each step.

| Log | Meaning |
|---|---|
| `is not supported` | there are no offsets for this game version; the supported ones are listed |
| `slot not ready` | the game is still starting |
| `a menu is in the game already` | another menu, or this one from before: restart the game |
| `nothing was changed` | the line before it says what was missing |
| `natives 3/4` | an address is wrong for this version; the next lines say which |
| `memory: hooked yes, stage 0` | the game did not read the controller, or could not run the routine |
| `memory: the game ended at stage 0` | the system does not let the game run code from its data |
| `Hooks gone yes` | loading failed; restart the game to get its memory back |
| `another loader is already running` | it was sent twice; the first one goes on |
