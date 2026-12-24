# API

Include `ol/ol.hpp` to get all of it. Each header in `base/include/ol/` explains its functions; this page is the
overview. The other headers in `base/` are private, and including one from `menu/` does not compile.

Everything is in the namespace `ol`, so most files start with `using namespace ol;`. What a file keeps to itself goes
in an unnamed namespace, `namespace { ... }`.

The code is C++20 and runs inside the game without a standard library. There is no `std::string`, `new` or `printf`,
and there are no exceptions. Use variables outside of functions, and a `TextWriter` to build text. Such a variable
must have a value the compiler can work out, because nothing runs constructors.

## Pages (`menu.hpp`)

A page is a title and an array of items. The menu handles moving, scrolling and changing values.

| Item | Row |
|---|---|
| `Section("Health")` | a heading |
| `Action("Heal", heal)` | runs `void heal()` or `void heal(const Item &item)` |
| `Toggle("God mode", godMode)` | a `bool` |
| `Number("Speed", speed, speedRange, "%")` | an `int32_t` with an `IntRange`, or a `float` with a `FloatRange` |
| `Choice("Weather", weather, weatherNames)` | one of a list of names that ends with `nullptr` |
| `Submenu("Vehicle", vehiclePage)` | opens another page |
| `Info("Position", write)` | text from `void write(TextWriter &out)` |

An action can also be written on the spot: `Action("Heal", [] { ... })`.

Add to an item what it needs, in any order:

```cpp
Number("Speed", speed, speedRange, "%").icon(icons::car).onChange(applySpeed)
```

| | |
|---|---|
| `.icon(icons::car)` | an icon, then optionally another color than its own, and another icon behind it |
| `.icons(list)` | for a choice whose icon depends on its value: an `Icon` for each name |
| `.onChange(fn)` | after the user changes the value |
| `.onConfirm(fn)` | when the user presses Cross on a value, which then does not change |
| `.with(&data)` | for the item's own functions, which get it back with `item.context<Data>()` |
| `.needs(needs<menu::natives::x>)` | greys the item out in game versions without these |

For a list that changes, such as nearby vehicles, make the page and its items non-const and fill them in the page's
`opened` function.

A page of cars or weapons can show a picture of the selected item on a card beside the menu:

```cpp
Texture pictureOf(const Item &item) {
    return {.name = item.context<Car>().picture};
}

const Page carsPage = {.title = "Sports", .items = cars, .picture = pictureOf};
```

The card has the item's name above the picture and the page's title below it. The menu loads and releases the
textures. A picture is shown twice as wide as high, or in the middle of the card when it is `square`. A `name` of 0 is
no picture.

R3 searches the shown page and the ones below it, and shows the rows it finds on a page of their own, where they work
as usual. It leaves out pages with an `opened` function, unless they say with `keepsRows` that their rows work without
being on the screen. The pages of a `Catalog` do.

`selectedItem()` is the row under the cursor, or `nullptr` while the menu is closed. A feature can use it in its `frame`
to show in the world what the row stands for.

For a long list in groups, such as all cars, a `Catalog` from `catalog.hpp` makes the pages: one with the groups, and
one for each group with its entries and their pictures. With `gameNameOf` it shows the game's own names in the player's
language.

The names in `icons` say what they show. The game has many more for its map, which work by their name:
`icons::named("blip_store_tattoo")`.

`vehicle_list.hpp` and `weapon_list.hpp` have what a menu shows about each vehicle and weapon: its name, its kind and
its picture.

```cpp
for (const VehicleInfo &info : vehiclesOf(VehicleKind::Boat)) {
    log(nameOf(info));
}

const Texture picture = infoOf(Weapon::Crowbar)->picture;
```

`nameOf(info)` is the name in the player's language, or the English one when the game has not loaded its own. It can
change while the game runs, so ask for it again instead of keeping it. `gameText(key)` from `game_text.hpp` does the
same for any other text of the game, and `TextFile` for hundreds of texts at once.

`hashOf("name")` from `hash.hpp` gives the hash of a texture or model whose name you know.

## Features (`feature.hpp`)

A `Feature` is anything that happens outside the pages. List it in `features` in `menu/main.cpp`.

| Field | When |
|---|---|
| `settings` | its saved values |
| `init` | once, after the settings are loaded |
| `background` | every frame, also in loading screens |
| `frame` | every frame while the player is in control |
| `render` | each time the game draws its HUD |
| `hudGone` | when the HUD went, with every object in it |

The first four and the functions of menu items run on the game's script thread and may call natives. The game waits for
them, so spread long work over several frames.

`render` and `hudGone` run on the render thread. They cannot call natives, but they can use `gfx.hpp`, which is not part
of `ol.hpp`: it makes shapes, texts and images in the HUD, and opens the ones of the game. Read the rules in
[RENDERING.md](RENDERING.md) first.

## Settings (`settings.hpp`)

A `Setting` ties a variable to a key in `settings.ini`:

```cpp
constexpr Setting settings[] = {
    {"god_mode", godMode, false},
    {"run_speed", runSpeed, runSpeedRange},
    {"weather", weather, weatherNames, 0},
    {"paint", paintColor},      /* 0xRRGGBB, or noColor */
    {"favourites", favourites}, /* an array of ids */
};
```

The variable gets its initial or saved value before `init`, and is saved when the menu closes. Keys are shared by all
features, so start yours with the feature's name.

## The player, people and vehicles

```cpp
const Player player = Player::current();
player.heal();
player.setWantedLevel(0);
player.addMoney(500, Account::Bank);
player.inventory().giveWeapon(Weapon::Crowbar);

if (const Vehicle vehicle = player.vehicle()) {
    vehicle.repair();
    vehicle.setInvincible(true);
}
```

- `entity.hpp`: `Entity`, anything in the world: where it is, its speed, its health, and moving, freezing, hiding or
  removing it. An `EntitySwitch` applies something again and again so that it stays on.
- `person.hpp`: `Person`, an `Entity` that also has armour, clothes, an inventory and a vehicle, and that can walk
  somewhere, attack or follow the player.
- `player.hpp`: `Player`, a `Person` with a wanted level and money, who can teleport.
- `vehicle.hpp`: `Vehicle`, an `Entity` with seats, an engine and fuel, whose parts can be changed, or saved and put back on another one.
- `vehicle_part.hpp`: `VehiclePart`, such as an engine, a bumper or a livery, and `PartSlot`, where it goes.
- `inventory.hpp`: `Inventory`, the weapons and items of a person. `weapon.hpp` has the names of the weapons.
- `weapon_variant.hpp`: `WeaponVariant`, a special weapon with a fixed look, such as the gun of a character.
- `clothes.hpp`: `Clothes`, what somebody wears piece by piece: garments, hair, make-up, tattoos.
- `weapon_part.hpp`: `Gun`, one that somebody carries, whose parts can be changed: optics, magazines, camos, colours.

To put the first spoiler that fits on a car:

```cpp
static VehiclePart room[mostFittingParts];
for (const VehiclePart &part : vehicle.fittingParts(room)) {
    if (part.slot == PartSlot::Spoiler) {
        vehicle.fit(part);
        break;
    }
}
```

Another hat for the player:

```cpp
static ClothesPiece room[mostClothesInSlot];
const Clothes clothes = Player::current().clothes();
for (const ClothesPiece &hat : clothesFor(ClothesSlot::Hats, clothes.madeFor(), room)) {
    if (hat != clothes.pieceIn(ClothesSlot::Hats)) {
        clothes.putOn(hat);
        break;
    }
}
```

And the first camo on the gun in the player's hands:

```cpp
static WeaponPart room[mostGunParts];
const Inventory inventory = player.inventory();
const Gun gun = inventory.gun(inventory.currentWeapon());
for (const WeaponPart &part : gun.fittingParts(room)) {
    if (part.slot == WeaponSlot::Camo) {
        gun.fit(part);
        break;
    }
}
```

A gun does not show its new parts until they are in use. They arrive some frames after `fit`, so call `gun.useParts()`
in the frames that follow, until it returns true.

These objects only remember which one they mean, so copy them freely. One that is gone ignores what you do to it and
answers with zeros. `if (vehicle)` tells whether it is still there.

## The game

- `game.hpp`: the game version, whether the player is in control, a frame counter, a clock, temperatures, the
  fan, and the game's help box.
- `nearby.hpp`: everything in the world as an `EntityList`, and `eachNear` for what is around the player.
- `camera.hpp` and `ray.hpp`: where the camera is and looks, and what a straight line meets on its way.
- `motion.hpp`: gravity, and how high the ground or water below a place is.
- `requestVehicle` in `vehicle.hpp`, `requestPerson` in `person.hpp` and `requestProp` in `prop.hpp`: put something new
  in the world. This takes some frames, so they call you back. `vehicle_model.hpp` has the names of all vehicles.
  A `VehicleVariant` gives a vehicle one of the game's ready-made looks instead of a random one. `madeEntities()` in
  `made.hpp` lists all that they have made.
- `model.hpp` and `outfit.hpp`: load what those are made from. `Person::wear` puts an outfit on somebody.
- `explosion.hpp` and `particles.hpp`: explosions, and effects at a place or on an entity.
- `angle.hpp` and `random.hpp`: headings, sine and cosine, random numbers and places.
- `input.hpp`: `padInput()`, the controller in this frame. While the menu is open the game does not see the D-pad,
  Cross and Circle, nor R3 when that searches; it keeps the sticks and all other buttons.
  `hideWhileHeld(buttons::r3, buttons::padUp)` keeps a button of your own from the game while another one is held.

Most of these have a list of what they need from the game version, such as `particleNeeds` or `Player::moneyNeeds`.
Give it to the menu item: `.needs(needs<Player::moneyNeeds>)`.

For what has no function yet:

- `native.hpp`: call a native by its name, with the type of its result:
  `natives::entityHealth.call<int32_t>(Player::current())`. See [NATIVES.md](NATIVES.md).
- `memory.hpp`: `memory::read<float>(address)` and `memory::write<float>(address, value)`, and
  `memory::follow(address, 0x10, 0x280)` for a chain of pointers. Null and wild addresses are refused: reads give 0,
  writes give false.
- `offsets.hpp`: the names in the offsets files. `isKnown()` tells whether this game version has one. See
  [OFFSETS.md](OFFSETS.md).

## The screen

- `overlay.hpp`: `showOverlayText` shows a line of text for one frame, so call it from `frame`. Positions are on a
  stage of 3840 by 2160. There is room for 16 lines.
- `theme.hpp`: `config`, the look of the menu, which of its parts are shown, and the buttons that open it. Change it at
  any time.

## Other

- `keyboard.hpp`: `typeText("Name", "", use)` opens the console's keyboard, and calls `void use(const char *text)` when
  the player confirms what they typed.
- `text.hpp`: `TextWriter` builds text in an array and cuts it off when full:
  `TextWriter(text).append("Speed: ", speed, " km/h")`.
- `types.hpp`: `Vec3` with its length, direction and distances, `Handle`, the ranges, and `List`, a view of an array.
- `log.hpp`: `log("text")` writes a line to `loader.log` on the console.
- `ol_version.hpp`: `version::menuName`, `version::menu` and `version::base`.

## Tests

The tests run on your computer against a fake game, in `base/tests/support/`, where they may use the whole standard
library. `make test-menu` runs yours, `make test-base` the ones of the base. Any `.cpp` file in `menu/tests/` is
picked up.

- `check.hpp`: `TEST`, `CHECK` and `CHECK_EQUAL`.
- `game.hpp`: starts the menu, presses buttons and looks at the screen, with `test::start`, `test::choose` and
  `test::shows`. `test::put(menu::addresses::x, &variable)` gives one of your offsets a place.
  `test::putRest(needs<…>)` makes the rest of a list known, for a menu item that needs all of it.
- `recorded.hpp`: `test::Recorded<menu::natives::x>` stands in for a native and remembers how it was called.
- `fake_entities.hpp`: `test::FakeEntities`, people, vehicles or objects to have nearby.
