# Music

`music.hpp`

Plays the songs in `/data/<id>/music/` on the console, which the loader makes when it is not there. They take the place
of one of the game's radio stations, so they sound like the radio does and stop when it is off.

```cpp
constexpr uint16_t stationNumber = 64;

void playFirst() {
    Music::replaceStation(stationNumber);
    Music::play(0);
}

void playNext() {
    static int32_t song;
    if (Music::state() == Music::State::Ended) {
        song = (song + 1) % Music::songCount();
        Music::play(song);
    }
}

const Feature musicFeature = {.background = playNext};

constexpr Item items[] = {
    Action("Play my music", playFirst).needs(needs<musicNeeds>),
};
```

The number of a station is the 16 bits at `+0x08` of the game's data about it. The player still has to tune to it, and
it has to play something itself: only sounds that the game makes can be replaced.

| | |
|---|---|
| `songCount()`, `songName(song)` | sorted by name, at most 160 |
| `readFolder()`, `isReadingFolder()` | looks for new songs |
| `play(song)`, `stop()`, `setPaused(paused)` | one song; another follows without a gap when it is asked for at the end |
| `state()` | `Stopped`, `Loading`, `Playing`, `Ended`, or `Failed` for a file that cannot be read |
| `time()`, `length()` | in seconds |
| `replaceStation(number)` | 0 gives the station back to the game |

Files can be MP3, FLAC, OGG (Vorbis), or WAV with 16, 24 or 32 bits.
