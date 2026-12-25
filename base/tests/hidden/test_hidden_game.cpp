#include "check.hpp"
#include "hidden_game.hpp"

#include "ol_loader/inject.hpp"

using namespace ol;
using namespace ol::loader;

namespace {

constexpr LoadedCore core = {
    .trampolines = 0x700000000, .codeHooks = 0, .shared = 0, .tick = 1, .pad = 2, .render = 3, .image = 4, .sound = 5};

} // namespace

TEST(knowsAGameThatHidesItsCode) {
    const HiddenGame hidden;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::Ready);
    CHECK(check.game.process.hidesCode());
    CHECK(check.game.build == hidden.game.build);

    fakeProcess.version.clear(); /* then the size of the code tells it */
    CHECK(checkGame().game.build == hidden.game.build);
}

TEST(waitsUntilTheDataIsAsExpected) {
    const HiddenGame hidden;
    hidden.put(addresses::padSlot, hidden.game.address(addresses::padStub) + 6); /* not loaded yet */
    CHECK(checkGame().state == GameState::NotReady);
    CHECK(!DataHooks::prepare(hidden.game));

    hidden.put(addresses::padSlot, HiddenGame::padRoutine);
    hidden.put(addresses::soundSlot, hidden.game.address(addresses::imageRoutine));
    CHECK(checkGame().state == GameState::NotReady);
    CHECK(!DataHooks::prepare(hidden.game));

    hidden.put(addresses::soundSlot, HiddenGame::padRoutine); /* another tool's, outside the game */
    CHECK(checkGame().state == GameState::Ready);
    CHECK(DataHooks::prepare(hidden.game).has_value());

    fakeProcess.mappings[0].end += 0x4000; /* the code of another version */
    CHECK(checkGame().state == GameState::NotReady);
}

TEST(dataHooksGoInTogether) {
    const HiddenGame hidden;
    std::optional<DataHooks> hooks = DataHooks::prepare(hidden.game);
    CHECK(hooks.has_value());
    if (!hooks) {
        return;
    }
    CHECK(!hooks->install(hidden.game.process)); /* they lead nowhere yet */
    const MachineCode code = hooks->trampolines(core);
    CHECK(!code.empty() && code.size() <= LoadedCore::trampolinesSize);

    fakeProcess.writes = 0;
    fakeProcess.failAtWrite = 4; /* the last of them */
    CHECK(!hooks->install(hidden.game.process));
    CHECK_EQUAL(hidden.get(addresses::padSlot), HiddenGame::padRoutine);
    CHECK_EQUAL(hidden.get(addresses::imageSlot), hidden.game.address(addresses::imageRoutine));

    fakeProcess.failAtWrite = 0;
    CHECK(hooks->install(hidden.game.process));
    for (const AddressId slot :
         {addresses::padSlot, addresses::acquireSlot, addresses::imageSlot, addresses::soundSlot}) {
        CHECK(hidden.get(slot) >= core.trampolines && hidden.get(slot) < core.trampolines + code.size());
    }
}
