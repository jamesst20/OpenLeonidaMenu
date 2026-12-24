# Making your own menu

Everything you change is in `menu/`. Leave `base/` as it is, and updates will merge cleanly.

```
menu/
  config.mk      the name of your menu and its folder on the console
  VERSION        the version of your menu
  main.cpp       the first page, and the list of features
  theme.cpp      the color themes, each with two colors for its bars, and a background and text color if you like
  assets/        header.png and footer.png
  offsets/       your own game addresses, one file per game version
  pages/         one folder per entry of the first page
  tests/         your tests; may be empty
```

Every `.cpp` file under `menu/` is compiled, in any folder you like. For code that several pages use,
make for example `menu/common/`.

## First steps

1. Set the name and id in `menu/config.mk`, and the version in `menu/VERSION`.
2. Replace the images in `menu/assets/`. They are stretched to the panel, so keep the shape.
3. Remove what you do not want: delete its folder in `menu/pages/` and the lines in `menu/main.cpp` that
   mention it. If it has tests in `menu/tests/`, delete those too.
4. Run `make test`, then `make deploy PS5_HOST=<address>`.
5. To give your menu to others, commit your changes and run `make release`. The file in `build/release/` has the
   version and the commit in its name, and neither debug information nor the names of your folders.

## Example: a new page

This adds a *Player* entry with a switch that shows the player's position on the screen. The switch is
saved with the other settings.

`menu/pages/player/player.hpp`

```cpp
#pragma once

#include "ol/ol.hpp"

extern const ol::Page playerPage;
extern const ol::Feature playerFeature;
```

`menu/pages/player/player.cpp`

```cpp
#include "player/player.hpp"

using namespace ol;

namespace {

bool showPosition;

/* Runs every frame while the player is in control. */
void drawPosition() {
    constexpr TextBox box = {.x = 1720.0F, .y = 40.0F, .width = 400.0F, .height = 60.0F, .align = Align::Center};
    if (!showPosition) {
        return;
    }
    const Vec3 position = Player::current().position();
    char text[64];
    TextWriter(text).appendFixed(position.x, 1).append(", ").appendFixed(position.y, 1);
    const TextSpan spans[] = {{.text = text, .size = 40, .color = 0xFFFFFF}};
    showOverlayText(box, spans);
}

constexpr Setting settings[] = {
    {"player_position", showPosition, false},
};

constexpr Item items[] = {
    Section("Information"),
    Toggle("Show position", showPosition),
};

} // namespace

const Feature playerFeature = {.settings = settings, .frame = drawPosition};

const Page playerPage = {.title = "Player Menu", .items = items};
```

In `menu/main.cpp`, include the header and add one line to each list:

```cpp
#include "player/player.hpp"

    Submenu("Player Menu", playerPage).icon(icons::hanger), /* in items */

    &playerFeature,                                         /* in features */
```

A test, in `menu/tests/test_player.cpp`:

```cpp
#include "check.hpp"
#include "game.hpp"

using namespace ol;

TEST(showsThePosition) {
    test::start("player_position=1");
    test::frame();
    CHECK(test::shows("1.5, -2.3")); /* where the fake game puts the player */
}
```

A submenu is another `Page`, usually in its own file in the same folder. See `menu/pages/settings/` for a page
with one.

What else a page can use is in [API.md](API.md). To read or change something the base has no address
for, see [OFFSETS.md](OFFSETS.md).

## Taking updates

Add this project as a second remote once:

```sh
git remote add upstream <address of this repository>
```

Then, for each update:

```sh
git fetch upstream
git merge upstream/main
make test
```

If you did not touch `base/`, conflicts can only be in `menu/`, when we changed a page that you
changed or deleted too. Keep yours with `git checkout --ours <file>`, or `git rm <file>` when you had
deleted it.

To take only the base and none of our changes to the menu:

```sh
git fetch upstream
git rm -rq base
git checkout upstream/main -- base Makefile
make test
```

An update can add a game version. Your own addresses for it go in a new file in `menu/offsets/`. The
build lists the ones that are missing, and items that need them are greyed out in that version.

If you need something that only a change in `base/` can give, please propose it here, so every fork
gets it and yours stays easy to update.
