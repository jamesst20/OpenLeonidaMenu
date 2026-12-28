# Loader

The payload is a small program that runs beside the game. It puts the menu's code, the *core*, into the
game, and stays until the game closes to keep the log and the settings file, and to read songs.

```
  loader (its own process)                  game
  ------------------------                  -----------------------------
  picks the offsets, checks them            core and its table of addresses
  maps memory, copies the core    ------>   header and footer images
  points five calls at the core             trampolines for the five hooks
  saves log lines and settings    <------   shared block
  turns songs into sound          ------>   music in the shared block
```

The core runs inside the game, so a native call or a memory read is an ordinary call or read. The
loader reaches the game through the kernel's debug interface only. It never attaches to it as a
debugger with ptrace, because that breaks the game's pause menu.

## What happens, in order

| Step | File | |
|---|---|---|
| Wait for the game | `wait.cpp` | Up to five minutes for it to start, then a minute for its modules to load. If it closes before story mode, this starts again. A lock file stops a second loader. |
| Pick the offsets | `game.cpp`, `builds.cpp` | By the addresses of functions in the game's data, see [OFFSETS.md](OFFSETS.md). The version in the game's `param.json` is only used while there are none yet. |
| Check them | `game.cpp`, `verify.cpp` | Every native has its uid at its address, and the controller import looks as expected. Only reads. |
| Wait for story mode | `wait.cpp`, `story.cpp` | The player exists, the HUD is loaded and frames advance. Loading earlier can leave a black screen. |
| Share memory | `shared_memory.cpp`, `alloc.cpp` | The loader creates it. The game's own thread opens it through a small stub that is removed again, close to the game's code, so a 5-byte call reaches it. |
| Copy the core | `map.cpp` | Adjusts its addresses and fills in the `Host`: live offsets, images, settings. |
| Place the hooks | `hooks.cpp`, `stub.cpp` | Reads every write back. If one fails, all are undone. |
| Stay | `main.cpp`, `music_player.cpp`, `code_hooks.cpp` | Copies new log lines and saved settings to `/data/<id>/`, plays songs from `/data/<id>/music/`, and places the hooks that a menu asks for. |

## Notifications

The loader has no window, so it uses notifications of the console, from `notify` in `log.cpp`. The first one shows that it is
running: *Waiting 5 minutes for the game to start*, or *Game found* when the game is there. After that it only
speaks up when it stops, with the reason. In story mode the menu itself shows which buttons open it.

## The five hooks

| Hook | Place | Calls |
|---|---|---|
| Frame | the lock call inside the `playerHandle` and `entityPosition` natives | `ol_core_tick` |
| Controller | import slot of `scePadReadState` | `ol_core_pad`, then hides from the game what the menu uses, and writes the right stick |
| Render | `Acquire` in the render context's vtable | `ol_core_render` |
| Image | `LoadProtocolImage` in the ImageCreator's vtable | `ol_core_image` |
| Sound | the first routine in the vtable of a playing sound | `ol_core_sound`, on the audio threads |

The last four call what was in the slot before, so another tool's hook keeps working. The core starts
by itself on the first hooked call after the loader has written the address of the table to
`ol_boot_host`. Several calls can come per frame, so the tick compares the game's frame number.

A backport of the game or another tool can have changed one of the two lock calls. `frame_source.cpp` then leaves both
alone and uses `script_slot`, the routine in the game's data that runs a script. The stub that opens the shared memory
goes the same way.

A menu can add hooks of its own while the game runs, with [`CodeHook`](api/code-hooks.md). The core leaves the request in
the shared block, as only the loader can change the game's code. The loader compares the code, writes a trampoline, and
puts a jump to it in place of the code. The trampoline keeps all registers.

## A game that hides its code

On firmware 14.40 and 14.42, the code of an official copy of the game can be run, but neither read nor changed. The
debugger says that a read worked, but copies nothing. It does not write to the game's data either.

`Process::lookAtCode` finds this out by reading some code twice. Then the loader uses only the game's data. On all other
consoles nothing changes. This way needs kstuff, which makes system calls inside the game.

| Step | File | What is different |
|---|---|---|
| Check the offsets | `game.cpp` | The code has the size of this version, and four slots in the data hold the known routines. The natives cannot be checked. |
| Share memory | `remote.cpp` | kstuff opens the shared memory in the game, without the stub. |
| Write to the game | `physical.cpp`, `page_tables.cpp` | Only for the hooks. Through the physical memory, one page at a time. |
| Let the core run | `process.cpp` | Its code and the trampolines can be run but not written, and the rest the other way round. |
| Place the hooks | `hooks.cpp` | Only those in the game's data. `script_slot` gives the frames instead of the calls inside two natives. |
| Hooks of a menu | `code_hooks.cpp` | Refused. The options that need a [`CodeHook`](api/code-hooks.md) do nothing. |

**Never touch hidden code through the physical memory, not even to read it: the whole console goes down.**
`writeDataPage` looks at the page tables first and refuses every page that can be run. The functions `kernel_proc_copyin`
and `kernel_proc_copyout` of the SDK do not, so they may not be used here.

The tick comes right after a script had its turn, on the same thread. It may not come from the controller's hook: that one
runs on another thread than the scripts, and a player who was put into a vehicle there could not walk any more.

To try this way on a console that shows the code, run `make clean` and then `make HIDE_CODE=1`. The loader then acts as if
it could not read it. Run `make clean` again before a normal build.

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

`SharedBlock` in `base/core/include/core/shared.hpp`. The core writes log lines into a ring of 32, and the
settings text between two steps of a counter, so the loader can tell a finished save from one in
progress. While the game closes, its memory reads as zeros; the loader checks that a save is whole
before it replaces the file.

## Memory that is gone

`memory.cpp` asks the system whether an address can be read or written before it touches it, once per page and frame.
For now it only logs what it would refuse, and refuses nothing: the system can be wrong. On firmware 14.42 it says that
the game's own pool, from `0x80000000000` to `0x90000000000`, is not there, although it is. Logs from more firmwares
have to show what else it is wrong about.

When the menu starts, it tries three addresses of which it knows the answer, and measures the time. When something is
not as expected, it does not ask again.

Each area of 256 MB is logged once, and the pool once as a whole, up to 24 lines. When the game goes on after such a
line, the system was probably wrong about that address, or it was only looked at and not read. When the game crashes
right after it, it was probably an old pointer.

## Music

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

The game has only 3 to 4 MB left, so the menu does not use the game's memory. The loader creates shared memory, which the
console counts as the loader's, and the game opens it. Gigabytes are free there: a menu of 131 MB loaded and ran next to
the game. The console frees the memory when the game closes. The core with all its arrays, the two images and the shared
block are in it. The loader has the same memory, so it reads and writes there directly while the menu runs.

Code in the game that asks the console for memory still gets it from those 3 to 4 MB. Use an array in the core instead.

The images get 256 colours each, which `base/tools/embed_images.py` chooses.

## When it does not work

Read `/data/<id>/loader.log`. The first line has the versions of the menu and the base and the Build ID, which is the
commit that the menu was built from. The next ones have the game version and each step. The log starts anew each time
the menu is sent, and the one before stays as `loader.prev.log`.

| Log | Meaning |
|---|---|
| `is not supported` | there are no offsets for this game version; the supported ones are listed |
| `slot not ready` | the game is still starting |
| `another tool reads the controller` | it was there first, and both work |
| `natives 3/4` | an address is wrong for this version; the next lines say which |
| `the code at … is not the expected one` | a hook of the menu does not fit this version, or another tool changed the same place; only that option does not work |
| `the call at … was changed` | a backport or another tool was there first; the menu uses the scripts instead and works as usual |
| `the script slot … holds …` | that was changed too, so nothing gives the menu its frames |
| `no shared memory` | the console did not give the loader memory; the number is the error |
| `the game did not open the shared memory` | the game was not allowed to open or map it, or its frame hook did not run |
| `the code is hidden, its size MISMATCH` | the game has another version than its files say |
| `routines 3/4` | the game is still starting, or an address is wrong for this version; the next lines say which |
| `memory: check only logs, rights 3 3 0` | the system's answers are as expected; after `OFF`, it is not asked again |
| `memory: would refuse to read …, rights 0` | the system says that this address is not there (0) or cannot be written (1); it was not refused |
| `kstuff does not answer` | this copy of the game needs it; load it first |
| `does not let its code at … be changed` | only the option that needs this hook does not work |
| `another loader is already running` | it was sent twice; the first one goes on |
