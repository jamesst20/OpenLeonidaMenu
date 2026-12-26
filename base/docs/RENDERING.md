# Rendering

The menu is drawn by the game's own user interface engine, GFx (Scaleform). It adds its objects to the
movie of the story-mode HUD, so it gets the game's fonts, icons and smooth scaling. There is no other
renderer: without the HUD the menu does not open.

| File in `base/core/src/` | |
|---|---|
| `view.cpp` | what is on the screen, copied from the tick to the render thread |
| `render.cpp` | builds the objects and places them |
| `widget.cpp` | the switches, sliders and arrows on the rows, and the scrollbar |
| `explanation.cpp` | what the selected row does, in one or two lines under the menu |
| `panel.cpp` | sizes and position of the panel |
| `wheel_view.cpp` | the quick wheel |
| `preview.cpp` | the picture on the card beside the menu |
| `html.cpp` | the text of a text field |
| `gfx.cpp` | shapes, text, images and effects on top of the engine's calls |
| `images.cpp` | the images the menu serves to the engine |
| `hud.cpp` | finds the HUD movie |

## Finding the HUD

The render hook gets a *holder* for every movie: the HUD, the map, the pause menu and off-screen
passes. The names of the fields are in the `values` group of the offsets file.

- The movie's asset path contains `,824569,` for the HUD. Several holders share it; the one on screen
  has at least 10 children.
- When a save is reloaded, the HUD keeps its addresses while other movies are destroyed, and their
  context addresses are given to new movies. A context alone does not identify a movie.
- When the movie goes, everything attached to it goes too. The core then forgets its objects and
  builds them again in the next one.

## Rules of the engine

Each of these took a crash or a blank menu to find:

- Its calls report success as **any non-zero byte**. Declared as `bool`, the compiler may test for 1.
- It links every object it returns into a list **by the address of the variable** that receives it.
  That variable must stay in place while the movie lives, so it cannot be on the stack. Only a value that is released
  before the function ends can be.
- The objects have to be set again **on every render**, not only when something changes.
- An image is loaded with a `flash.display.Loader` and arrives later. **Resizing it before its `width`
  is above 0** blanks the whole menu.
- A **filter only works on a text field**. On anything else it fills the bounds with black.
- `beginGradientFill` works, with its arrays and matrix made by the movie like any other object.
- An icon's loader is kept and reused with `unload` and `load`.

## Two styles

The user chooses between them in Settings > Layout > Menu style. A menu needs nothing extra for the second one.

- **Classic**: one panel, and a page takes the place of the one before.
- **Categories**: the first page stays on the left, and L1 and R1 go to its next or previous submenu.
  `Panel::ofCategories` has the place of the left panel. `Page::note` writes a short text beside a page's name there,
  such as the version beside *About*.

## Pictures of the buttons

The hints show the pictures that the game uses in its own help texts. `ButtonIcon` in `ol/gfx.hpp` makes one of the
game's objects for them and tells it the number of the picture, one of `ButtonPicture`.

- Its position is its top left corner, and it is 64 units high before it is scaled.
- Only the numbers in `ButtonPicture` are known to work.
- When the object cannot be made, the hints show the names of the buttons instead.

## Images

The engine asks for an image by a URL, and the image hook answers the menu's own ones.

| URL | Image |
|---|---|
| `img://0/1869375489`, `...490` | header and footer, from `menu/assets/` |
| `img://0/1869375491` | the blurred scene |
| `img://7862371198674901435/<texture>` | a map icon the game has loaded, as a signed 32-bit number |

## The preview card

The card beside the menu is part of the movie, but its picture is not: the game draws it over the movie
with the native `drawTexture`, called by the tick in every frame.

The native adds an entry to a list, `drawLists`, that the game empties once per frame. Some scripts run before that
and some frames run none, so the tick alone would leave gaps and the picture would flicker. The render hook
therefore looks into the list of the frame that is being drawn, and adds the last entry again when it is missing.

- The pictures are textures the game streams from disk. Each is alone in a dictionary, and both have
  the same 64-bit name.
- `textureRequest` loads one and returns a slot, `textureRelease` gives the slot back. The game counts
  requests, so each one needs exactly one release. There are 100 slots for the whole game.
- `textureLoaded` tells when it can be drawn. Until then the card keeps the previous picture.
- The pictures of the items above and below are requested too, so that moving slowly shows no delay.
- A texture is released a few frames after its last use, because the game may still be drawing it.

## The frosted panel

The game keeps a blurred copy of the scene while the counter `blurRequests` is above zero. The menu
adds one while it is open. That copy is stretched over the whole stage, cut to the rounded panel with a
mask, darkened to 45 % and covered with a `0A0A0A` sheet at 40 %. The shadow around it is a stack of
translucent rounded rectangles.

The coloured bars behind the title and the selected row are shapes in the same layer as the header and footer, so that
the rounded corners cut them when those are switched off.

Text uses `$font30`, the game's menu font, unless the user chooses another one of the fonts that the game has loaded.
