# A second program beside the menu

`companion.hpp`

A menu can bring another program along, such as one that does something for the game which does not belong into the menu, or
one with another licence. It stays a program of its own: a payload for the ELF loader of the console, as the menu is one. Our
loader starts it, and passes messages between the two.

## Building it in

In `menu/config.mk`, name a file with the rule that builds it:

```make
COMPANION_RULES := helper/build.mk
```

That file has a rule for `$(COMPANION)`, the finished ELF file. It is packed into the payload of the menu. Without
`COMPANION_RULES`, nothing of this is there.

## In the menu

```cpp
bool usesHelper;

void followHelper() {
    if (!Companion::isThere()) {
        return;
    }
    Companion::setWanted(usesHelper);
    while (const Companion::Message *message = Companion::next()) {
        if (message->kind == 'S') {
            log(message->text);
        }
    }
}

void greetHelper() {
    if (!Companion::send('H', "hello", 5)) {
        showProblem("The helper is still busy.");
    }
}

constexpr Item helperItems[] = {
    Toggle("Use the helper", usesHelper).shownWhile(Companion::isThere),
    Action("Say hello", greetHelper).partOf(usesHelper),
};

constexpr Setting helperSettings[] = {
    {"use_helper", usesHelper, false},
};

const Feature helperFeature = {.settings = helperSettings, .background = followHelper};
```

- `setWanted(true)` starts it when it does not run yet. From then on, the loader starts it as soon as the menu is sent, also
  before the game is open. `/data/<id>/companion` is there for as long as that is so.
- `setWanted(false)` ends the connection, and it is no longer started. The program itself goes on, so it should end when
  the game closes.
- `state()` is `Starting` for up to 20 seconds, then `Connected` or `Failed`. One that ended is not started again before the
  player switches it off and on.
- `send` takes one message at a time, of up to 8191 bytes. `next` gives them in their order, of up to 40960 bytes each.

## In the other program

It listens on port 8116 of the console itself (`127.0.0.1`). The loader connects to it, and again after another build of the
menu took over. There is never a second one: before it starts the program, the loader looks whether one answers there.

Each message has its kind and the size of its text before it, both with 4 bytes, the lowest one first. The kinds are up to
you. The loader reads the next one once the menu is done with the last one, so sending may have to wait.
