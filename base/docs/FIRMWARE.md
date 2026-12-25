# Newer firmware

*[Türkçe](FIRMWARE.tr.md)*

On newer firmware, such as 14.40 and 14.42, the code of a game can only be run. The debugger reports success when it
reads such a page, but copies nothing, and neither reads nor writes of code are possible. Do not try it through the
kernel's direct map of the physical memory: that takes the whole console down.

`Process::lookAtCode` notices this in `game.cpp`, and then the loader only uses the game's data. This way needs
[kstuff](https://github.com/EchoStretch/kstuff-lite), which makes system calls in the game. Everything else stays the
same, and on other firmware nothing changes.

| Step | File | Difference |
|---|---|---|
| Check the offsets | `game.cpp` | The size of the code has to fit the version, and the slots have to hold the known routines. |
| Map memory | `kstuff.cpp` | kstuff runs `mmap` in the game. The stub in the game's code is not needed. |
| Write | `physical.cpp`, `page_tables.cpp` | The debugger's write fails. Data is written through its physical address, after the page tables say that it is a data page and the bytes there are the expected ones. |
| Copy the core | `map.cpp` | Its code can be run but not written, and its variables the other way round. The host table, the images and the shared block are in memory that the loader has too. |
| Place the hooks | `data_hooks.cpp` | The four hooks in the game's data. There is no frame hook: the controller's hook runs the tick, with the lock that the frame hook's call takes. |
| Hooks of the menu | `code_hooks.cpp` | Refused. The options that need a [`CodeHook`](api/code-hooks.md) do nothing. |

The tick does not run inside a script then. Natives that need a current script have not all been tried this way.

## What was tried

The menu loads and opens in story mode on firmware 14.40 and 14.42, with original copies of the game in version
01.003.001. Other kinds of copies have not been tried.

## When it does not work

[LOADER.md](LOADER.md#when-it-does-not-work) explains the log. These lines only come up here:

| Log | Meaning |
|---|---|
| `the game hides its code, and kstuff does not answer yet` | kstuff has to be loaded first |
| `code size MISMATCH` | the offsets are for another version of the game |
| `slots 2/3` | the game is still starting, or an address is wrong for this version; the next lines say which |
| `this copy of the game does not allow the hook at …` | a hook of the menu was refused; only that option does not work |
