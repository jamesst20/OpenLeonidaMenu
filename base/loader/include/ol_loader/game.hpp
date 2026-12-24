#pragma once

#include <cstdint>
#include <string>

#include "ol_loader/builds.hpp"
#include "ol_loader/process.hpp"

namespace ol::loader {

/* The running game and what is known about its version. */
struct Game {
    Process process;
    std::string title;
    const Build *build = nullptr;
    uint64_t base = 0;
    uint64_t padSlotValue = 0; /* the controller routine the game used when it was checked */

    [[nodiscard]] uint64_t address(AddressId id) const { return build->entry(id.index, base); }
    [[nodiscard]] uint64_t value(ValueId id) const { return build->entry(id.index, base); }
};

enum class GameState : uint8_t {
    Ready,
    Missing,
    NotReady,    /* still loading, or changed by another tool */
    Unsupported, /* no offsets for this version */
};

struct GameCheck {
    GameState state = GameState::Missing;
    Game game;
    std::string version; /* empty when it could not be read */
    std::string detail;  /* what was found, for the log */
};

/* Finds the game, picks the offsets for its title and version, and checks that they fit the running
 * code. Only reads. */
GameCheck checkGame();

/* Logs the natives that are not where the offsets say. */
void logMismatches(const Game &game);

} // namespace ol::loader
