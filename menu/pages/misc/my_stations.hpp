#pragma once

#include "misc/station_tiles.hpp"

/* The stations of the player on the radio wheel. Each one takes the place of a station that the game keeps for itself.
 */
class MyStations {
  public:
    /* The station of the game in whose place one of the player is. */
    static StationId at(int32_t place);

    /* The other way round, or -1 for any other station. */
    static int32_t placeOf(StationId station);

    /* As its folder is called. */
    static const char *nameOf(int32_t place);

    /* The names of all, for a row to choose one. */
    static void writeNames(const char *(&names)[ol::Music::mostStations + 1]);

    /* Puts them on the wheel and keeps them there: call it in every frame. False when that does not work. */
    bool show();
    void hide();

  private:
    /* One that is on the wheel, and what the game had there. */
    struct Place {
        bool isShown = false;
        uint32_t order = 0;
        ol::AddedText name;
    };

    bool putOnTheWheel(int32_t count);
    void showNames(int32_t count);
    void showTiles(int32_t count);

    Place places_[ol::Music::mostStations];
    StationTiles tiles_;
    uint32_t namedAt_ = 0; /* the frame, or 0 when that is due */
};

/* The rows of the player's stations: with their pictures, and how many songs they have. */
extern ol::Page myStationsPage;

/* What a row of that page does. */
void playMyStation(int32_t place);
