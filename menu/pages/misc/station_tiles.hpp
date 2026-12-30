#pragma once

#include "misc/radio.hpp"

/* What the radio wheel shows for a station. */
struct StationTile {
    StationId station = 0;
    uint32_t nameKey = 0; /* of the text with its name */
    uint64_t picture = 0; /* the name of a texture that has its dictionary for itself, or 0 */
    uint64_t unknown = 0;
};

static_assert(sizeof(StationTile) == 0x18, "it must match the game");

/* The game has a list with these for its own stations. This puts a longer one in its place. */
class StationTiles {
  public:
    static constexpr int32_t mostAdded = ol::Music::mostStations;

    /* Adds them to those of the game, in place of what was added before. False when the game's list is not there. */
    bool add(ol::List<const StationTile> tiles);

    /* Gives the game its own list back. */
    void takeBack();

  private:
    struct GameList {
        uintptr_t tiles;
        uint16_t count;
        uint16_t room;
    };

    static constexpr int32_t mostInGame = 56;

    /* Where the game has it, or 0. */
    static uintptr_t place();
    [[nodiscard]] bool isInPlace() const;

    StationTile tiles_[mostInGame + mostAdded] = {};
    GameList before_ = {};
};
