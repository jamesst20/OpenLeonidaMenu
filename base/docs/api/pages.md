# Pages

`menu.hpp`, `icons.hpp`, `catalog.hpp`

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
| `Action("Heal", heal)` | runs `void heal()` or `void heal(const Item &item)` |
| `Toggle("God mode", godMode)` | a `bool` |
| `Number("Speed", speed, speedRange, "%")` | an `int32_t` with an `IntRange`, or a `float` with a `FloatRange` |
| `Choice("Weather", weather, weatherNames)` | one of a list of names that ends with `nullptr` |
| `Submenu("Vehicle", vehiclePage)` | opens another page |
| `Info("Position", write)` | text from `void write(TextWriter &out)` |

Add to an item what it needs, in any order:

| | |
|---|---|
| `.icon(icons::car)` | an icon, then optionally another color than its own, and another icon behind it |
| `.icons(list)` | for a choice whose icon depends on its value: an `Icon` for each name |
| `.withoutPosition()` | for a choice between numbers: no "2 / 5" after the name |
| `.onChange(fn)` | after the user changes the value |
| `.onConfirm(fn)` | when the user presses Cross on a value, which then does not change |
| `.about("Cars drive over water")` | a sentence that is shown under the menu while the item is selected |
| `.with(&data)` | for the item's own functions, which get it back with `item.context<Data>()` |
| `.needs(needs<...>)` | greys the item out in game versions without these: see [natives.md](natives.md) |

An explanation is for a name that does not say it all: what the item needs, which button works it, what stays when it is
switched off. It has room for two lines, about 90 characters, and gets smaller when it is longer. It stands above the menu
when there is no room below, and is left out when there is none at all. The user can switch it off with
`config.theme.showsExplanations`. An `Item` has the pointer in any case, so only the text itself takes memory. The text
has to stay in memory, like the label.

The names in `icons` say what they show. The game has many more for its map, which work by their name:
`icons::named("blip_store_tattoo")`.

`isMenuOpen()` tells whether the menu is open. `selectedItem()` is the row under the cursor, or `nullptr` while it is
closed. A feature can use it to show in the world what the row stands for.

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

The [quick wheel](quick-wheel.md) only takes rows of pages without that function, or with `hasFixedRows`.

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
it is `square`. A `name` of 0 is no picture.

`.note` writes a short text beside the name of a page in the first list, when the user has chosen the *Categories* style:

```cpp
const Page notedPage = {.title = "About", .note = [](TextWriter &out) { out.append("v", version::menu); }};
```

## A row that the player picks

`menu_row.hpp` lets the player choose any row of the menu, such as for a button of their own. After `pickRow`, the next
row that they press Cross on is not used but given to you. `useRow` then does what Cross does with it:

```cpp
uint32_t kept[2]; /* a setting can keep them */

constexpr Item items[] = {
    Action("Pick a row", [] { pickRow([](const MenuRow &row) { row.write(kept); }); }),
    Action("Use that row", [] { useRow(MenuRow::of(kept)); }),
};
```

Submenus open as always. Plain numbers cannot be picked, nor can the rows of a page with an `opened` function, unless it
has `hasFixedRows`.

## Long lists in groups

For a list such as all cars, a `Catalog` makes the pages: one with the groups, and one for each group with its entries
and their pictures.

```cpp
constexpr CatalogEntry guns[] = {
    {.name = "Crowbar", .id = static_cast<uint64_t>(Weapon::Crowbar)},
    {.name = "Sledgehammer", .id = static_cast<uint64_t>(Weapon::Sledgehammer)},
};
constexpr CatalogGroup groups[] = {{.name = "Heavy tools", .entries = guns}};

void give(const CatalogEntry &entry) {
    Player::current().inventory().giveWeapon(static_cast<Weapon>(entry.id));
}

extern Page toolsPage;

void openTools(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {.groups = groups, .choose = give, .needs = needs<Inventory::weaponNeeds>};
    catalog.open(toolsPage);
}

Page toolsPage = {.title = "Tools", .opened = openTools};
```

With `gameNameOf` it shows the game's own names in the player's language.
