#pragma once

#include "ol/ol.hpp"

/* One of the game's sounds that goes on until it is stopped, heard all around the player:
 *
 *     SoundLoop sea({.set = textKeyOf("underwater_sounds"), .sound = 0x88ab7c5c});
 *     sea.setOn(isUnderWater);
 *
 * Call setOn every frame, as the game drops its sounds when another save loads. */
class SoundLoop {
  public:
    struct Name {
        uint32_t set;
        uint32_t sound;
    };

    explicit constexpr SoundLoop(const Name &name) : name_(name) {}

    void setOn(bool on);

    [[nodiscard]] bool isOn() const { return sound_ >= 0; }

    static constexpr auto needs =
        ol::listOf<menu::natives::soundSetOpen, menu::natives::soundSetClose, menu::natives::soundSetHas,
                   menu::natives::soundCreate, menu::natives::soundStart, menu::natives::soundStop,
                   menu::natives::soundFree>;

  private:
    void start();
    void stop();

    Name name_;
    int32_t set_ = -1;
    int32_t sound_ = -1;
};
