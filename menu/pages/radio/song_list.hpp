#pragma once

#include "radio/radio.hpp"

/* A song, by links into what the game knows about its sounds. */
struct Song {
    uint32_t track = 0;
    uint32_t trackId = 0; /* what the game says is playing */
    uint32_t list = 0;    /* the kind of list that it comes from */
    uint32_t name = 0;
    uint16_t number = 0; /* of its texts, or 0 when it has none */
    uint8_t station = 0; /* its place in the list of stations */
};

/* Reads the songs of the stations, each only once. */
class SongReader {
  public:
    static constexpr int32_t mostInStation = 128;

    /* Gets ready to read some stations in this frame. */
    SongReader();

    /* They are overwritten by the next call. */
    [[nodiscard]] ol::List<const Song> read(int32_t station);

    /* In the player's language, or else as the makers of the game call it. */
    void writeTitle(ol::TextWriter &out, const Song &song) const;
    void writeArtist(ol::TextWriter &out, const Song &song) const;

  private:
    ol::TextFile texts_;
};
