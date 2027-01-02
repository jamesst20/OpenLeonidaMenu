#pragma once

#include "ol/ol.hpp"

/* The pops that the game's own engines make, with their sound and their flame. */

inline constexpr auto enginePopsNeeds =
    ol::listOf<menu::addresses::vehicleData, menu::addresses::modelData, menu::addresses::vehicleSoundFind,
               menu::values::vehicleAudio, menu::values::audioOwner, menu::values::audioSounds,
               menu::values::engineAudio, menu::values::engineState, menu::values::popTime, menu::values::popGas,
               menu::values::engineClock, menu::values::popCharge, menu::values::popDone, menu::values::popLimits,
               menu::values::popFlags, menu::values::popSound>;

/* What the engine that sounds now keeps about its pops. Get it anew in each frame. */
class EnginePops {
  public:
    /* False if the engine is off, or not one that is known. */
    static EnginePops of(const ol::Vehicle &vehicle);
    explicit operator bool() const { return state_ != 0; }

    /* Milliseconds of the game's clock: of the last pop, and now. */
    [[nodiscard]] uint32_t last() const;
    [[nodiscard]] uint32_t clock() const;

    /* Asks for one more. Call it in each frame until last() changes. */
    void again(bool isGas) const;

    /* Keeps the engine from the pop that it makes by itself. Call it in each frame in which there should be none. */
    void quiet() const;

    /* What the game knows about this kind of engine. */
    [[nodiscard]] uintptr_t data() const { return data_; }

  private:
    uintptr_t state_ = 0;
    uintptr_t data_ = 0;
};

/* When an engine may pop. */
struct PopLimits {
    float gap;  /* seconds from one pop to the next */
    float revs; /* the fewest, as a part of the most */
};

/* The sound of a pop rolls dice twice. The first number is for how big it is: it has to be below the chances of the
 * vehicle, for a pop that can be heard, one with a flame, and a big one. The second number has to be above a limit, or
 * it is only a crackle. Some vehicles also stay silent for a while after each pop. */
struct PopDice {
    float middle;   /* of the first number */
    float spread;   /* to both sides */
    float limit;    /* for the second number */
    uint32_t pause; /* milliseconds */
};

/* Where the game has them, from the start of its sounds. All are 0 if they are not known. */
struct PopDicePlaces {
    uintptr_t number = 0; /* the middle, and then the spread */
    uintptr_t limit = 0;
    uintptr_t pause = 0;
};

/* Lets one kind of engine pop, faster and with few revs, for as long as its pops last. Most never do by themselves. All
 * vehicles with this engine share what this changes, so give it back soon. */
class FreePops {
  public:
    /* Without choosesSound the vehicle sounds as always, as it also does if its sound is not made as the others. */
    void start(const EnginePops &pops, bool choosesSound);

    /* For the next pops, which can all be heard: a loud one with a flame, or only a crackle. */
    void choose(bool isBang);
    void stop(); /* at any time, also when the vehicle is gone */

  private:
    uintptr_t place_ = 0; /* from the start of the game's data, which can move */
    PopLimits own_ = {};
    uint32_t ownAnswer_ = 0; /* whether it pops */
    PopDicePlaces places_;
    PopDice ownDice_ = {};
    PopDice setDice_ = {}; /* what this wrote there last */
};
