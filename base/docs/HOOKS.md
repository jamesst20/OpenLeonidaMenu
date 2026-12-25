# Places in the game

What is known about the addresses in `base/offsets/01.003.001.json`, and how to find them again in
another version. The files of the other versions have the same names. Byte patterns were found exactly
once in both 01.002.001 and 01.003.001. `??` stands for any byte. Facts marked *guess* come from reading the code only.

## Frame: `frame_hook`, `second_frame_hook`

The call to `lock_acquire` inside the native `player_handle` (`0x6f98eb0`; `0x707c1d0` in 01.002.001).

- The native reads the player from `player_ped`, calls `0xb40400(entity, &out, 2)` for its handle and
  returns zeros without a player.
- The lock is at `0xe9d3610`. `0x401040` takes it and `0x400ff0` releases it. `rdi` holds the lock at
  the call, and `rbx` and `r15` are in use.
- Scripts call the native several times per frame, and not at all in loading screens.
- In some frames no script calls it, up to one in five. So the same call inside the native `entity_position`
  (`0x6e7eb20`; `0x6f5d2e0` in 01.002.001) is hooked too, at +0x31. The core runs only once per frame.
- To find it, search for the uid: `48 b9 77 8a 9d f6 1f f1 71 64`. The function starts 0x7c bytes
  before it, and the hooked call is at +0x2b.

## Controller: `pad_slot`, `pad_stub`

The import of `scePadReadState`, symbol `YndgXqQVV7c`. `pad_stub` is `jmp [pad_slot]`. To find the slot,
look the symbol up in the import relocations (`DT_JMPREL`).
All stubs look alike and their numbers differ between versions, so find the one that jumps through that slot.

- Called once per frame for each open controller, from `0x8789f70`.
- The game reads the buttons at `+0x00` of the sample and whether the controller is connected at
  `+0x4c`. Bit 31 of the buttons belongs to the system and must be kept.
- The sticks are the four bytes at `+0x04`: left x and y, right x and y, with 128 in the middle. The quick wheel puts the
  right one there while it is open.
- Pattern at `0x8789fac`, just before the call:
  `8b bf b0 05 00 00 85 ff 78 ?? 48 8d b5 60 ff ff ff e8`

## Render: `acquire_slot`, `acquire_routine`

Slot 8 of the render context's vtable at `0xa626e80`. The game calls it when a thread takes over the GFx
renderer to draw a movie. Slot 9 releases it.

- Pattern at `0x1d4fc13`, 0x23 bytes into the routine:
  `4c 8b b7 c0 00 00 00 4d 85 f6 74 ?? 64 48 8b 04 25 00 00 00 00 80 b8 f8 ff ff ff 00`

## Images: `image_slot`, `image_routine`

Slot 2 of the ImageCreator's vtable at `0xa73b680`. Every `img://` image of a movie goes through it.

- To find it, look for the text `img://%ld/%d:%d,%d,%d,%d`, the function that uses it, and the vtable
  entry that points to that function.
- `gfx_texture_image` (`0x905b7f0`) wraps a texture the game has loaded as an image.

## Sounds: `sound_slot`, `sound_routine`, `sound_buffers`, `sound_clock`

Everything that plays is a sound with its own vtable pointer. Slot 0 of the vtable at `0xa6f1688` makes the next 256
samples of a streamed one and returns whether there are any. The game compares the slot with the routine it knows, and
calls through the slot when it finds another.

- In a sound, `+0x08` has the number of a buffer for each channel (`0xffff` for none), `+0x34` the number of the radio
  station it belongs to, and `+0x78` how many channels it has. A station has the same number at `+0x08`.
- A buffer is 256 floats from -1 to 1. The first one is at the pointer at `+0x28` of `sound_buffers`.
- The count at `+0x1548` of `sound_clock` goes up each time all sounds have made their samples.
- To find the slot, look for the routine that compares the first entry of a vtable with four known routines, one after
  the other. The first of them is `sound_routine`.

## Texts: `text_files`, `text_plain`, `text_forms`

`text_files` is `{pointer to entries, u64, u32 count}`. An entry is `{pointer to a handle, u64 key}`, and the pointer
is 0 while the file is not loaded. Only the player's language is in memory.

- The file is at `+0x10` of the handle, and its table header at `+0x08` of the file.
- In the header, `+0x08` is the number of memory blocks. After a pointer for each block, from `+0x10`, comes the
  table: `{u32 groups, u32 texts, pointer}`.
- A group has 16 tags of a byte and then 16 slots of `{u64 key, pointer to a text}`. A key belongs in group
  `(key >> 7) & (groups - 1)` with the tag `key & 0x7f`, or in the next group when that one is full. `0x80` is an
  empty slot.
- A text starts with its vtable. `text_plain` has the characters at `+0x08`. `text_forms` has a count at `+0x08` and
  a pointer to its forms at `+0x10`, 32 bytes each, which start with a pointer to the characters.
- To find `text_files`, look in memory for the key of a known text, and follow the pointers back from its file.

## Parts of vehicles: `vehicle_parts`, `vehicle_variants`

Both are pointers to a table of assets: the count at `+0x14`, and at `+0x18` a pointer to where each asset is, counted
from `asset_memory` and sorted by the id of the asset.

- An asset has its data at `+0x10`, a byte at `+0x19` that is 1 when it is loaded, and its id at `+0x1c`.
- The data of a part has the slot at `+0x0c`, and at `+0x10` the item in `item_catalog` that describes it. A slot is the
  `textKeyOf` of a plain word, such as `engine` or `bumper_f`.
- A variant is one of the ready-made looks of a vehicle, with the hash of its model at `+0x28`. At `+0x20` in its data
  are how many parts it has and, 8 further, a pointer to their ids. The parts that fit a model are the ones in its looks.
- `item_catalog` has the described items at `+0x110`, 0x30 bytes each and sorted by id, and their count at `+0x118`. An
  item has a pointer to its fields at `+0x10` and their count at `+0x18`. The field `0x73186832` is the key of the name.
- `vehicle_look` gives what a vehicle wears: `look_parts` is the count, and 4 further is a pointer to pointers to parts.

## Other places

Not used by the base. They may help with a feature.

| Address | |
|---|---|
| `0x1476b90` | the main frame function; calls the input step at `0x1476ce7` |
| `0x6dc66f0` | runs once per frame and empties the script drawing list at `0xc6a6a40` |
| `0x51ef70` | `bool zone_flag(index, bit, position)`: whether an area has a flag set |
| `0x5cdbc26` | writes the flags of an area |
| `0x147e1e7` | the zone check for damage, a call to `0x51ef70` |
| `0x7bdb30` | *guess*: whether two characters are friendly to each other |
| `0x2b561c0` | *guess*: tests the line of fire while aiming |
| `0x1384820` | *guess*: decides between swimming and walking |
| `0xd62b0b` | *guess*: reads the "in water" flag of a character |
| `0x163f7f0` | *guess*: updates the water physics of an entity |
| `0x1833755` | *guess*: tyre smoke settings |
| `0x856b13e` | *guess*: builds the list of markers in the world |

Code pages can be run but not read. Check an address with `memory::isReadable` before reading it; code
addresses are refused.
