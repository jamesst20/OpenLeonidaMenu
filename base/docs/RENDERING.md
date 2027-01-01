# Rendering

The menu is drawn by the game's own user interface engine, GFx (Scaleform). It adds its objects to the
movie of the story-mode HUD, so it gets the game's fonts, icons and smooth scaling. There is no other
renderer: without the HUD the menu does not open.

| File in `base/core/src/` | |
|---|---|
| `view.cpp` | what is on the screen, copied from the tick to the render thread |
| `render.cpp` | builds the objects and places them |
| `movement.cpp` | where things are on the way from the last state to this one |
| `widget.cpp` | the switches, sliders, arrows and samples of a color on the rows, and the scrollbar |
| `explanation.cpp` | what the selected row does, in one or two lines under the menu |
| `panel.cpp` | sizes and position of the panel |
| `wheel_view.cpp` | the quick wheel |
| `color_picker_view.cpp` | the panel where the player picks a color |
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
- When [another build](LOADER.md#sending-another-build) takes over, the movie stays. So the core takes its objects out of
  it and releases each one.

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
  `Panel::ofCategories` has the place of the left panel.

In both, `Page::note` writes a short text beside a page's name, such as the version beside *About*.

## Movement

The state of the menu changes at once, and only the drawing takes a moment to follow. The tick works out where things
are (`Movement`), and the render thread draws them there. All of it goes by the time that passed, in real time.

| | Seconds |
|---|---|
| the bar of the selected row, the scroll bar, the knob of a switch, a slider | 0.08 |
| a page, from the right when it is opened and from the left when the player goes back | 0.12 |
| the menu when it opens and closes | 0.1 |

- A new goal on the way to the last one is reached at once, so quick presses never leave the bar behind.
- While a held direction goes on, the bar and the control move evenly instead. They reach each goal just when the next step
  is due, so they neither stop in between nor fall behind by more than a step.
- A frame of 0.09 s or longer ends every movement.
- When a list gets other rows while it is open, its bar jumps with the selected row.
- The rows are in a layer of their own, `page_`. Moving that one takes the same calls as leaving it where it is. The texts
  are not cut at the edge of the panel, so a page only comes a short way and is faint at first.
- A menu that fades out is closed: the game has the buttons back, and the view keeps what it showed last.
- `config.theme.movesSmoothly` turns all of it off.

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
| `img://0/1869375491` | the blurred scene |
| `img://0/1869375492` | `icons::gear`, which `gear.cpp` draws |
| `img://0/1870000001` to `...016` | the headers of the built-in themes, from `menu/themes/` |
| `img://0/1870000018` and higher | the header of a [theme of the player](THEMES.md), with a new number each time |
| `img://<name>/<number>` | the picture of a [station of the player](MUSIC.md), whose name starts with `4F4C5354` in hexadecimal |
| `img://7862371198674901435/<texture>` | a map icon the game has loaded, as a signed 32-bit number |

The game's own menus draw a texture without a URL, by the names of its dictionary and itself, or by a name alone.
`lendOwnPictures()` puts four [hooks in the code](HOOKS.md#textures-of-the-games-own-interface) there, so that they find
the pictures of the stations as well.

A theme of the player can have a header of its own. `themes.cpp` asks the loader for it when the theme changes, and the
old one stays until it answers. Only the panel that shows the header loads it, as the game's memory for images is
small.

## The preview card

The card beside the menu is part of the movie, but its picture is not: the game draws it over the movie
with the native `drawTexture`, called by the tick in every frame.

The native adds an entry to a list, `drawLists`, that the game empties once per frame. The tick can come before that, so
it alone could leave gaps, and the picture would flicker. The render hook therefore looks into the list of the frame that
is being drawn, and adds the last entry again when it is missing.

The bars under the picture belong to the movie. They have two texts each, which are made once and hidden while the card
has fewer bars. The tick places the picture and the render the rest, so both make their `Card` with the same number of
bars. Beside a wide menu the card is narrower, so that it stays on the screen.

- The pictures are textures the game streams from disk. Each is alone in a dictionary, and both have
  the same 64-bit name.
- `textureRequest` loads one and returns a slot, `textureRelease` gives the slot back. The game counts
  requests, so each one needs exactly one release. There are 100 slots for the whole game.
- A request for a texture that does not exist is not refused, but never loads. `texture_names.cpp` looks into the game's
  own list of them first, so that such an item has no card.
- `textureLoaded` tells when it can be drawn. Until then the card keeps the previous picture.
- A texture says how wide and high it is once it is loaded. A picture with `ownShape` follows that.
- The pictures of the items above and below are requested too, so that moving slowly shows no delay.
- A texture is released a few frames after its last use, because the game may still be drawing it.

## The color picker

It is beside the menu like the card, but smaller, so that what gets the color stays visible in the middle of the screen.
With categories it takes their place (`Panel::beside`).

The field has a color for each point with only three fills: the hue, white that fades out to the right, and black that
fades in to the bottom. The bar has a gradient for each of its six parts. Both are drawn once and stay in their shapes, so
only another hue draws the field again. The markers and samples are in a shape of their own above them, which is drawn in
every render like the rest of the menu.

## The frosted panel

The game keeps a blurred copy of the scene while the counter `blurRequests` is above zero. The menu
adds one while it is open. That copy is stretched over the whole stage, cut to the rounded panel with a
mask, darkened and covered with a sheet in the background of the theme. A border is a slightly
larger rounded rectangle behind the panel. There is no shadow around it.

The bars behind the title, the selected row and the button hints are shapes in the same layer as the header, so that the
rounded corners cut them.

The selected row has colours of its own, as its bar may be bright. While the bar glides, a row gets them once it is more
than half covered. Texts on the menu have no shadow; only those that stand free over the game do.

Text uses `$font30`, the game's menu font, unless the user chooses another one of the fonts that the game has loaded.
That font has no Chinese, Japanese or Korean letters, so a text with those uses `$font11`. The game gives that one the
letters of the language that it runs in. `embedFonts` makes no difference.
