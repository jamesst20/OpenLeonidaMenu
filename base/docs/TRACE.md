# Seeing what the menu changes in the game

For those who work on a menu. A build with `TRACE` tells the programs that listen to the [HTTP API](HTTP_API.md) each
thing that the menu changes in the game, while it happens. So a feature that does something wrong can be watched from a
computer, without a build made for that one question.

```sh
make TRACE=1     # each write to the game's memory
make TRACE=2     # each call of a native too
```

The result is in `build-trace/`, apart from the usual build in `build/`, so neither needs `make clean` before the
other. `TRACE=0` is a usual build.

A usual build has none of this in it: no code, and no room in the shared block. **Do not give a build with `TRACE`
away:** it is slower, and it tells everybody on the network what the player does. So `make release` stops with an error
when `TRACE` is set, and the Build ID of such a build ends with `-trace`, in About, in `loader.log` and in `GET /v1/info`.

## Listening

Switch on *Allow external apps* and ask for the events, as always. A build with `TRACE` adds events with the name `trace`,
and `GET /v1/info` has `"trace": 1` or `2` in its answer.

```sh
curl -N http://<console>:8114/v1/events
```

```
event: trace
data: {"kind":"write","frame":7200,"address":"0x1123f3d280","from":"0x1200a4c1","size":4,"times":1,"before":"0000c842","after":"00004843"}

```

| Field | Meaning |
|---|---|
| `kind` | `write`: to the game's memory, with `memory::write`. `refused`: a write to an address that may not be written, so nothing was done. `native`: a call of one. `lost`: so many records were written faster than they could be sent. `missed`: so many were not written, because another thread wrote one at the same moment |
| `frame` | The frame of the game since the menu was loaded, as in `/v1/info` |
| `address` | Where it was written, or the routine of the native |
| `from` | The place in the menu's code that did it. Take the address of the core from the line `map: core at` in `loader.log` away from it, and look the rest up in `build/core.sym` |
| `size` | The bytes that were written, or the number of arguments |
| `times` | How often this place has done the same by now |
| `before`, `after` | The bytes that were there and those that were written, at most the first 16. Of a native: its first two arguments, and its result |

Nothing is kept while no program listens.

## The same again

A feature that is on does the same in every frame. So the same thing from the same place is told the first time, and
then the 2nd, 4th, 8th time and so on, with `times`. A write counts as the same while it writes the same bytes to the
same address; another value starts anew, so every change of a value is there. A native counts by the place that calls
it and by the person, vehicle or object that it is about, when that is its first argument. What else it passes does not
count: that is new in most frames. Each of its events shows the call of that moment.

The count starts anew when the same thing has not happened for about ten seconds (300 frames of the game), so what a
feature does only now and then is told each time. It also starts anew for everything when one more program begins to
listen, so a listener that connects late still gets each thing from its first time on.

## What it does not see

- Code of a menu that changes the game through a pointer of its own, without `memory::write`.
- What a native changes inside the game. The event has what went in and what came back.
- More than one thread at the same moment: the second one is only counted, and told as `missed`.
- The reads. There are far too many of them.

## How it works

`trace.cpp` in the core writes records into the `TraceBox`, from `memory::writeBytes` and from `NativeCall::run`. The
`TraceBox` is a block of its own at the end of the shared block, with room for 4096 records, and only a build with
`TRACE` has it: all other blocks are where they are in a usual build. The loader passes them on in `MenuApi::passTrace`, up to 256 every 10 ms.
It can only tell, and takes no requests: like the rest of the API, it gives nobody access to the game's memory.
