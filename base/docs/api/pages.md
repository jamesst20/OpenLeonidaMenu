# Pages

`menu.hpp`, `icons.hpp`, `catalog.hpp`, `color.hpp`

A page is a title and an array of items. The menu does the rest: moving, scrolling and changing values.

```cpp
bool godMode;
int32_t speed;
int32_t weather;

constexpr IntRange speedRange = {.min = 100, .max = 500, .step = 50, .initial = 100};
constexpr const char *weatherNames[] = {"Sunny", "Rain", "Fog", nullptr};

constexpr Item items[] = {
    Section("Player"),
    Toggle("God mode", godMode).icon(icons::heart),
    Number("Speed", speed, speedRange, "%"),
    Action("Heal", [] { Player::current().heal(); }).needs(needs<Person::healthNeeds>),
    Section("World"),
    Choice("Weather", weather, weatherNames),
};

const Page examplePage = {.title = "Example", .items = items};
```

To show it, add `Submenu("Example", examplePage)` to another page, such as the first one in `menu/main.cpp`.

## Items

| Item | Row |
|---|---|
| `Section("Health")` | a heading |
| `Note("It works everywhere")` | a line of text about the row above it, which the cursor goes past |
| `Action("Heal", heal)` | runs `void heal()` or `void heal(const Item &item)` |
| `Toggle("God mode", godMode)` | a `bool` |
| `ToggleGroup("All lamps", lamps)` | one switch for several others: see [below](#one-switch-for-several) |
| `Number("Speed", speed, speedRange, "%")` | an `int32_t` with an `IntRange`, or a `float` with a `FloatRange` |
| `Choice("Weather", weather, weatherNames)` | one of a list of names that ends with `nullptr` |
| `ColorPicker("Lamp", lamp)` | any color, in a `uint32_t` as 0xRRGGBB: see [below](#a-color-of-the-players-own) |
| `Submenu("Vehicle", vehiclePage)` | opens another page |
| `Info("Position", write)` | text from `void write(TextWriter &out)` |

Add to an item what it needs, in any order:

| | |
|---|---|
| `.icon(icons::car)` | an icon, then optionally another color than its own, and another icon behind it |
| `.checkedWhile(isDone)` | a green check mark in the place of the icon, while `bool isDone(const Item &item)` says yes |
| `.dotWhile(hasNews)` | a dot at the right end, before the arrow or the control, while `bool hasNews(const Item &item)` says yes: see [below](#a-dot-for-something-new) |
| `.icons(list)` | for a choice whose icon depends on its value: an `Icon` for each name |
| `.color(0xE8705A)` | a small sample of that color on the row, or of what a function returns: see below |
| `.withoutPosition()` | for a choice between numbers: no "2 / 5" after the name |
| `.shows(write)` | for a submenu: a short text beside its arrow, such as what is chosen on its page. `write` gets a `TextWriter`, and the item when it asks for it. For a number or a color: a text in its place, such as "Off" for 0 |
| `.onChange(fn)` | after the user changes the value |
| `.onConfirm(fn)` | when the user presses Cross on a value, which then does not change |
| `.about("Cars drive over water")` | a sentence that is shown under the menu while the item is selected |
| `.with(&data)` | for the item's own functions, which get it back with `item.context<Data>()` |
| `.needs(needs<...>)` | greys the item out in game versions without these: see [natives.md](natives.md) |
| `.disabledWhile(isRandom, "The models are random")` | disables the item while this `bool` is on, for one that would do nothing then; who presses it is told the reason |
| `.disabledFor(whyNot)` | the same with a function that returns the reason, or `nullptr` while the item can be used. It is asked in every frame, so it should only return what is known already |
| `.partOf(isOn)` | for a row that belongs to a switch above it: only shown while this `bool` is on, a step to the right. A function that returns a `bool` works too |
| `.shownWhile(isWoman)` | the same for a row that belongs to no other one, so it does not stand to the right. Only with a function |
| `.copyOf(write)` | for a row that does the same as another one in its own place: a search and "Add to" use that one. `write` writes the way there, such as `all_slots/slot_3` |
| `.thereWhile(isFull)` | leaves the row out while `bool isFull(const Item &item)` says no, such as for an empty slot |

An explanation is for a name that does not say it all: what the item needs, which button works it, what stays when it is
switched off. It has room for two lines, about 90 characters, and gets smaller when it is longer. It stands above the menu
when there is no room below, and is left out when there is none at all. The user can switch it off with
`config.theme.showsExplanations`. An `Item` has the pointer in any case, so only the text itself takes memory. The text
has to stay in memory, like the label.

A row that is hidden by `partOf` or `shownWhile` keeps its value. A search, a hotkey, a pin and other programs still
reach it. One that `thereWhile` leaves out is not found by a search either. With it a page can have the same rows each
time, and so be `hasFixedRows`, although it shows only some of them.

Names on a page line up: the icons are shown when at least half of its rows have one, or when one has a color.

A sample is for a row that stands for a color, so that the player sees it before choosing. When it depends on the value,
give `color` a function, which returns `noColor` where there is no single honest one:

```cpp
constexpr const char *smokeNames[] = {"Natural", "Red", "Blue", nullptr};
constexpr uint32_t smokeColors[] = {noColor, 0xE02020, 0x2040E0};
int32_t smoke;

uint32_t smokeColor(const Item &item) {
    return smokeColors[*item.choice().index];
}

const Item smokeItems[] = {Choice("Smoke", smoke, smokeNames).color(smokeColor)};
```

The function is only called for rows in sight, but in every frame. The sample is at the right end, or beside the control,
so it leaves the icon alone. `rgb(red, green, blue)` makes a color from numbers up to 255, and `rgbOf` from parts up to 1.
`colorOf(part)` is the game's own color of a part of a [vehicle](vehicle.md#parts) or a [gun](inventory.md).

The names in `icons` say what they show. The game has many more for its map, which work by their name:
`icons::named("blip_store_tattoo")`.

## A dot for something new

A dot leads the player to something that they would not look for, without a message in the way of the game. Give it to the
row itself and to the rows that lead there, with the same function:

```cpp
bool isMailWaiting;

bool hasMail(const Item & /*item*/) {
    return isMailWaiting;
}

constexpr Item mailItems[] = {
    Info("Letter", [](TextWriter &out) { out.write("From {1}", Name{"Rosa"}); }).dotWhile(hasMail),
};
constexpr Page mailPage = {.title = "Mail", .items = mailItems};
constexpr Item doorItems[] = {Submenu("Mail", mailPage).dotWhile(hasMail)};
```

The function is asked for the rows in sight, in every frame, so the dot goes as soon as it says no. It should only return
what is known already. The dot has the color `changed_dot` of the [theme](../THEMES.md), or that of the text on the selected
row. It works in both layouts and beside the text of `.shows` or of a page's `note`. Other programs get it as
[`dot`](../HTTP_API.md#what-the-tv-shows).

## One switch for several

A `ToggleGroup` turns several switches on and off together. It keeps nothing itself: it is on when all of them are, off
when none is, and shows "Partial" in between. Cross, Left and Right turn all of them on, or all of them off when all are
on already.

```cpp
bool frontLamp;
bool rearLamp;
constexpr bool *const lamps[] = {&frontLamp, &rearLamp};

constexpr Item lampRows[] = {
    ToggleGroup("All lamps", lamps),
    Toggle("Front lamp", frontLamp).partOf([] { return true; }),
    Toggle("Rear lamp", rearLamp).partOf([] { return true; }),
};
```

- `partOf` with a function that always says yes only puts the rows a step to the right.
- The player's change calls `onChange` of the group, not those of its switches.
- Square gives each of its switches the first value of its [setting](features.md#settings).
- Everywhere else, such as on the wheel, on a hotkey and for [other programs](../HTTP_API.md), it works like a `Toggle`.
- For the rows that `showActiveRows` lists, add its switches and not the group, or the player sees the same thing twice.

## A color of the player's own

Cross on a `ColorPicker` opens a panel beside the menu, with a field for how strong and bright the color is and a bar for
the hue. The variable has each color on the way there at once, so whatever a feature colors with it in every frame shows
it already. For what has to be told, `onChange` is called for each:

```cpp
uint32_t lamp;
Channels light;

void changeLamp(const Item &item) {
    light = channelsOf(item.pickedColor());
}

constexpr Setting lampSettings[] = {{"example_lamp", lamp, 0xFFD080}};
constexpr Item lampItems[] = {ColorPicker("Lamp", lamp).onChange(changeLamp).about("The light above you")};
```

Cross keeps the color. Circle puts the old one back, and so does whatever else closes the menu or leaves the page, with a
last `onChange`. So a feature has nothing to put back itself, and a color that was only looked at is never saved.

- The row shows the color and its number, or "None" for `noColor`. `.shows` can write something else, and `.color` can
  show another sample, such as the color that is used instead. The picker starts with that one.
- Square on the row gives it the first color of its [setting](features.md#settings). It is only `noColor` again, also for
  other programs, when it is that at first.
- A row on a hotkey, on the wheel or in Quick access opens the menu with the picker.
- For a list of names with one more for a color of the player's own, put the picker below it with
  `.partOf([] { return smoke == ownSmoke; })`.

`color.hpp` has what the picker counts with: `channelsOf(color)` for red, green and blue, and `hsvOf(color)` for hue,
saturation and value, which `rgbOf` turns back into the same color.

`isMenuOpen()` tells whether the menu is open. `selectedItem()` is the row under the cursor, or `nullptr` while it is
closed. A feature can use it to show in the world what the row stands for. `isPageOpen(page)` tells whether the menu is
open on a page, or on one that was opened from it: for what should end when the player leaves the page. A menu that was
closed opens on the same page again.

`closePage()` goes back to the page before, for one on which the player only picks something. `closePage(page)` leaves
that page also from those that were opened from it, such as the group of a catalog.

## A window

A page with `isWindow` is shown alone in the middle of the screen, whatever the place and the style of the menu are, and
the game nearly stands still until the player leaves it. It is for a choice about what the player just did, with the
subject in its title. For Yes or No, use [`ask`](screen.md#a-question-before-something-bad) instead.

```cpp
constexpr Item answers[] = {Action("Sell it", [] { showHelp("Sold."); }), Action("Give it away", [] { showHelp("Gone."); })};

const Page questionPage = {.title = "Car: Karin", .items = answers, .isWindow = true};
```

## A list that changes

Make the page and its items without `const`, and fill them in the page's `opened` function.

```cpp
constexpr int32_t mostCars = 20;

Vehicle cars[mostCars];
Item carItems[mostCars];
int32_t carCount;

extern Page carsPage;

void repair(const Item &item) {
    item.context<Vehicle>().repair();
}

void findCars(const Page & /*page*/) {
    carCount = 0;
    eachNear(EntityKind::Vehicle, 50.0F, [](const Entity &entity) {
        if (carCount < mostCars) {
            cars[carCount] = entity.asVehicle();
            carItems[carCount] = Action("Repair this one", repair).with(&cars[carCount]);
            carCount++;
        }
    });
    carsPage.items = {carItems, carCount};
}

Page carsPage = {.title = "Cars nearby", .opened = findCars};
```

Cross on a number opens the console's keyboard to type one, which is brought into the range. A number with `onConfirm`
keeps Cross for that.

Square gives a number or a choice its normal value, when its variable is in a table of settings. A dot after the label
shows that the value is not the normal one.

R3 searches the shown page and the ones below it. It leaves out pages with an `opened` function, unless they say with
`keepsRows` that it fills them with the same rows each time, such as those of a catalog, or with `hasFixedRows` that it
only looks up the values of rows that are always there. Both are called again before a found row is used.

L3 goes from a row that a search found, or one on [quick access](shortcuts.md), to its own place in the menu.

It looks for each word in the label of a row. Give a row more words to be found by with `.foundBy("banner ensign")`, and
an entry of a catalog with its `foundBy`, in a catalog with `usesFoundBy`: that is how `Karin` finds the cars that Karin
makes. When several catalogs have the same entries, give it to one of them, and such a search lists each entry once.
When the player types one of these words in full, the rows that have such words come first: `Karin` shows the cars to
spawn, and below them every other row with "Karin" in its label.

The player can only [add rows to something](shortcuts.md) from pages without that function, or with `hasFixedRows` or
`keepsRows`.

## Pictures

A page can show a picture of the selected item on a card beside the menu.

```cpp
Texture pictureOf(const Item &item) {
    return item.context<WeaponInfo>().picture;
}

Item weaponItems[1];

void fillWeapons(const Page & /*page*/) {
    const WeaponInfo &crowbar = *infoOf(Weapon::Crowbar);
    weaponItems[0] = Info(nameOf(crowbar), nullptr).with(&crowbar);
}

const Page weaponsPage = {.title = "Weapons", .items = weaponItems, .opened = fillWeapons, .picture = pictureOf};
```

The menu loads and releases the textures. A picture is shown twice as wide as high, or in the middle of the card when
it is `square`. One with `ownShape` gets the shape of the game's texture. A `name` of 0 is no picture, and neither is one
that the game does not have.

`pictureOf(part)` and `pictureOf(piece)` give the picture of a [vehicle part](vehicle.md#parts) or of
[clothes](clothes.md).

With `facts`, up to four bars and a last line stand under the picture. The menu asks for them in every frame, so they can
follow something that changes:

```cpp
Texture sedanPicture(const Item & /*item*/) {
    return infoOf(VehicleModel::Emperor85)->picture;
}

void writeSpeed(PictureFacts &out, const Item & /*item*/) {
    constexpr float fast = 100.0F; /* metres per second */
    const float speed = Player::current().lastVehicle().speed();
    char text[16];
    TextWriter(text).append(static_cast<int32_t>(speed), " m/s");
    out.addBar("Speed", text, speed / fast);               /* full at 1 */
    TextWriter(out.caption).append("The last one I used"); /* or else it is the title of the page */
}

constexpr Item sedanItems[] = {Info("Sedan", nullptr)};
const Page sedanPage = {.title = "Sedans", .items = sedanItems, .picture = sedanPicture, .facts = writeSpeed};
```

`.note` writes a short text beside the name of a page in the first list, when the user has chosen the *Categories* style:

```cpp
const Page notedPage = {.title = "About", .note = [](TextWriter &out) { out.append("v", version::menu); }};
```

## Long lists in groups

For a list such as all cars, a `Catalog` makes the pages: one with the groups, and one for each group with its entries
and their pictures.

```cpp
constexpr CatalogEntry guns[] = {
    {.name = "Crowbar", .id = static_cast<uint64_t>(Weapon::Crowbar)},
    {.name = "Sledgehammer", .id = static_cast<uint64_t>(Weapon::Sledgehammer)},
};
constexpr CatalogGroup groups[] = {{.name = "Heavy tools", .entries = guns}};

LastUsed lastTools;
constexpr Setting toolSettings[] = {{"last_tools", lastTools.numbers()}};

void give(const CatalogEntry &entry) {
    lastTools.add(entry);
    Player::current().inventory().giveWeapon(static_cast<Weapon>(entry.id));
}

extern Page toolsPage;

void openTools(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {
        .groups = groups,
        .choose = give,
        .needs = needs<Inventory::weaponNeeds>,
        .lastUsed = &lastTools,
    };
    catalog.open(toolsPage);
}

Page toolsPage = {.title = "Tools", .opened = openTools};
```

`factsOf` writes what stands under the picture of an entry, like the `facts` of a page.

With `areNames` the names are the same in [every language](languages.md) of the menu, as for vehicles.
With `gameNameOf` it shows the game's own names in the player's language.

`groupRow` and `entryRow` add to the rows what a name does not say, such as how many there are to find, or a check mark
on those that the player has. `aboveEntries` puts one more row on top of each group:

```cpp
constexpr CatalogEntry bars[] = {{.name = "Crowbar", .id = static_cast<uint64_t>(Weapon::Crowbar)}};
constexpr CatalogGroup owned[] = {{.name = "Tools", .entries = bars}};

bool isOwned(const Item &item) {
    return Player::current().inventory().hasWeapon(static_cast<Weapon>(item.context<CatalogEntry>().id));
}

constexpr Catalog ownedCatalog = {
    .groups = owned,
    .choose = [](const CatalogEntry &entry) { showHelp(entry.name); },
    .entryRow = [](const Item &row, const CatalogEntry & /*entry*/) -> Item { return row.checkedWhile(isOwned); },
};
```

A `LastUsed` puts the last entries that the player chose on top of the page with the groups, the newest first. An entry
that the catalog no longer has is left out. For a page that leads to several catalogs, such as one for each kind of
place, `LastUsed::writeRows` writes the same rows.
