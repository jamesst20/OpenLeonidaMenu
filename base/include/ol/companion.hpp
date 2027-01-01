#pragma once

#include "ol/types.hpp"

namespace ol {

/*
 * Another program that the menu brings along: base/docs/api/companion.md tells how to add one. The loader starts it
 * beside the game, and passes messages on:
 *
 *     Companion::setWanted(true);
 *     Companion::send('H', "hello", 5);
 *     while (const Companion::Message *message = Companion::next()) {
 *         ...
 *     }
 *
 * Call all of it from `frame` or `background` of a feature, or from a page.
 */
class Companion {
  public:
    enum class State : uint8_t {
        Off,
        Starting,
        Connected,
        Failed, /* it did not start, or it ended */
    };

    struct Message {
        uint32_t kind = 0;
        const char *text = ""; /* with a zero at its end */
        int32_t size = 0;
    };

    /* The longest message, to it and from it. */
    static constexpr int32_t mostToIt = 0x2000 - 1;
    static constexpr int32_t mostFromIt = 0xA000;

    /* Whether the menu was built with one. */
    [[nodiscard]] static bool isThere();

    /* Starts it now, and from then on each time that the menu is loaded, also before the game is open. With false it is
     * no longer started, and the menu no longer hears from it. One that runs already goes on. */
    static void setWanted(bool isWanted);

    [[nodiscard]] static State state();

    /* One message at a time. False while the last one is still on its way, or for one that is too long. */
    static bool send(uint32_t kind, const char *text, int32_t size);

    /* The next message, or nullptr. Its text is there until the next call. */
    [[nodiscard]] static const Message *next();
};

} // namespace ol
