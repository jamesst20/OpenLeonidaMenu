#pragma once

#include "core/host.hpp"

#include <string>

/*
 * A pretend game to run the menu in. Start it, then press buttons and look at what is on the screen:
 *
 *     test::start();
 *     test::openMenu();
 *     test::choose("Misc Menu");
 *     CHECK(test::shows("Overlay Menu"));
 */

namespace ol {

class FakeMovie;

namespace test {

/* Starts over with the given text in settings.ini and themes of the player, and runs until the menu can be shown. */
void start(const char *settings = nullptr, List<const OwnTheme> themes = {});

/* The same without a HUD, for tests that render one themselves. */
void startWithoutHud(const char *settings = nullptr, List<const OwnTheme> themes = {});

/* One game frame: the controller, the tick, then the render of the HUD. Returns the buttons hidden
 * from the game. */
uint32_t frame(uint32_t buttons = 0);

/* The same with the right stick held like this for the frame. */
uint32_t frame(uint32_t buttons, const Stick &rightStick);

/* So many frames without a button. */
void frames(int32_t count);

/* Presses and lets go, which takes two frames. */
void press(uint32_t buttons);

/* The buttons that open and close the menu at first. */
inline constexpr uint32_t openCombo = buttons::r3 | buttons::padRight;
void openMenu();

/* Moves to the row with this label. Returns false when the page has none. */
bool select(const char *label);

/* Moves to the row and presses Cross. */
bool choose(const char *label);

/* The color that the selected row shows a sample of, or noColor. */
uint32_t selectedSample();

/* Whether the last frame had this text. */
bool shows(const char *text);

/* What the game and the console know. Tests change it as they like. */
struct State {
    Host host = {}; /* what the core was started with */

    int32_t frameIndex = 0;
    uint64_t clock = 1'000'000; /* microseconds */
    int32_t cpuTemperature = 0;
    int32_t chipTemperature = 0;
    int32_t fanSpeed = 0;
    void *player = nullptr;
    int32_t loading = 0;
    int32_t focus = 0;
    uint8_t warp = 0;
    int32_t blurRequests = 0;
    int32_t blurSize[2] = {};

    /* The help box. `onHelp` is called by it, to go into the core again from inside the game. */
    void *helpManager = nullptr;
    uint8_t helpEnabled = 1;
    std::string help;
    int32_t helpCalls = 0;
    void (*onHelp)() = nullptr;

    Stick leftStick;
    Stick rightStick; /* as the player holds it */
    Stick seenStick;  /* what the game got to see of it in the last frame */
    Stick seenLeftStick;

    FakeMovie *hud = nullptr;
    bool isHudVisible = false; /* while false, frames pass without a render of the HUD */

    /* The last settings that the menu saved, and how often it did. */
    std::string saved;
    int32_t saves = 0;
};

extern State game;

/* Gives an address or native a place in this program, such as a function or a variable. */
template <typename T> void put(OffsetId id, T *thing) {
    game.host.offsets[id.index] = reinterpret_cast<uintptr_t>(thing);
}

inline void put(ValueId id, uint64_t value) {
    game.host.offsets[id.index] = value;
}

/* Makes a list known, for a menu item that needs all of it. What has no place yet is a function that does nothing. */
void putRest(const OffsetId *needs);

/* As in a game version that does not have it. */
inline void remove(OffsetId id) {
    game.host.offsets[id.index] = unknownOffset;
}

} // namespace test

} // namespace ol
