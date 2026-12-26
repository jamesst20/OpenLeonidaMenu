#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

namespace ol {

/*
 * Plays songs from the folder `files::music` on the console, in the place of a radio station of the game. So it sounds
 * like the radio does, gets quiet when somebody talks, and only plays on while the station is heard:
 *
 *     Music::replaceStation(number);
 *     Music::play(0);
 */
class Music {
  public:
    enum class State : uint8_t { Stopped, Loading, Playing, Ended, Failed };

    /* Looks for new songs, which takes a moment. */
    static void readFolder();
    [[nodiscard]] static bool isReadingFolder();

    /* Sorted by name. */
    [[nodiscard]] static int32_t songCount();
    [[nodiscard]] static const char *songName(int32_t song);

    /* A song that ends does not start another one: see state(). */
    static void play(int32_t song);
    static void stop();
    static void setPaused(bool paused);
    [[nodiscard]] static State state();

    /* Of the song that plays, in seconds. */
    [[nodiscard]] static int32_t time();
    [[nodiscard]] static int32_t length();

    /* The number is the one that the game gives to the sounds of the station. 0 for none. */
    static void replaceStation(uint16_t number);
};

inline constexpr auto musicNeeds = listOf<addresses::soundBuffers, addresses::soundClock>;

} // namespace ol
