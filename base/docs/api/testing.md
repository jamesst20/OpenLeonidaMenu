# Tests

The tests run on your computer against a fake game, in `base/tests/support/`. There they may use the whole standard
library. `make test-menu` runs yours, and `make test-base` those of the base. Any `.cpp` file in `menu/tests/` is picked
up.

This one checks that a native is called:

```cpp test
#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "ol/ol.hpp"

using namespace ol;

TEST(freezesThePlayer) {
    using Freeze = test::Recorded<natives::entityFreeze>;
    test::start();
    Freeze::use();
    Player::current().setFrozen(true);
    CHECK_EQUAL(Freeze::count, 1);
}
```

- `check.hpp`: `TEST`, `CHECK` and `CHECK_EQUAL`.
- `game.hpp`: starts the menu, presses buttons and looks at the screen, with `test::start`, `test::choose` and
  `test::shows`. `test::put(menu::addresses::x, &variable)` gives one of your offsets a place.
  `test::putRest(needs<...>)` makes the rest of a list known, for a menu item that needs all of it.
- `recorded.hpp`: `test::Recorded<menu::natives::x>` stands in for a native and remembers how it was called.
- `fake_entities.hpp`: `test::FakeEntities`, people, vehicles or objects to have nearby.

`test::frames(30)` lets 30 frames go by, for what you started with the [Scheduler](scheduler.md). The clock of the fake
game stands still. Move it with `test::game.clock += 1'000'000;`, which is a second, for a task that waits for seconds.
It counts at most a quarter of a second for each frame, so go in smaller steps.
