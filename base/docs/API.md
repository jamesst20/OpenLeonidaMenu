# API

This is what a page or feature can use. Include `ol/ol.hpp` to get all of it. Each header in `base/include/ol/` explains
its functions. The pages below explain how to use them, with examples that you can copy.

```cpp
void startDay() {
    Player::current().heal();
    World::setWeather(Weather::Sunny);
    Scheduler::later({.seconds = 3.0F}, [] { showHelp("Have a nice day."); });
}

constexpr Item items[] = {
    Action("Start the day", startDay).needs(needs<Person::healthNeeds, World::weatherNeeds>),
};

const Page dayPage = {.title = "My day", .items = items};
```

## The menu

- [Pages](api/pages.md): rows, switches, choices, lists and pictures
- [Features and settings](api/features.md): what happens outside the pages, and what is remembered
- [The screen](api/screen.md): messages, questions, text on the screen, the look of the menu
- [Texts in other languages](api/languages.md): names, sentences with parts, and the language files
- [Themes of the players](THEMES.md): their own colours and pictures, from files on the console
- [The controller and the keyboard](api/input.md)
- [Rows at hand](api/shortcuts.md): quick access, hotkeys and pinned rows
- [The quick wheel](api/quick-wheel.md): rows of the menu to use while playing

## When something happens

- [Events](api/events.md): the player dies, gets into a vehicle, is wanted by the police
- [Scheduler](api/scheduler.md): run something later, or again and again

## The world

- [World](api/world.md): time, weather, what is nearby, explosions, the ground
- [New vehicles, people and objects](api/spawning.md)
- [The camera and rays](api/camera.md): what the player looks at
- [Particles](api/particles.md): sparks, smoke and fire
- [Hooks in the game's code](api/code-hooks.md): a routine of yours at any place in it
- [Music](api/music.md): songs from files, on radio stations. [Your own music](MUSIC.md) tells players how to add them

## Who and what is in it

- [Entity](api/entity.md): anything in the world
- [Person](api/person.md): people and animals
- [Player](api/player.md): money, wanted level, teleporting
- [Vehicle](api/vehicle.md): seats, engine, fuel and parts
- [Weapons and items](api/inventory.md)
- [Clothes](api/clothes.md)

## Tools

- [The game, numbers and places](api/game.md)
- [Text](api/text.md)
- [A second program beside the menu](api/companion.md): one that comes with the menu, and talks to it
- [Beyond the classes](api/natives.md): calling natives, reading memory
- [Tests](api/testing.md): trying your code without a console

## Rules for all code

- Everything is in the namespace `ol`, so most files start with `using namespace ol;`. What a file keeps to itself goes
  in an unnamed namespace, `namespace { ... }`. The examples leave both out.
- The code is C++20 and runs inside the game without a standard library. There is no `std::string`, `new` or `printf`,
  and there are no exceptions.
- Use variables outside of functions for what you want to keep. Such a variable must have a value the compiler can work
  out, because nothing runs constructors.
- The other headers in `base/` are private, and including one from `menu/` does not compile.
- `make test-docs` compiles the examples in these pages, except the one for tests.
