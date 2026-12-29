#pragma once

#include "ol/ol.hpp"

#include <stddef.h>

namespace menu::detail {

/* One of the game's controls for how loud a kind of sound is. */
struct SoundControl {
    float unknown1[2];
    float volume;
    float volumeBefore;
    float target; /* it goes there over some time */
    float unknown2;
    float time;
    uint8_t unknown3[0x70];
    int16_t self;
    int16_t before; /* the next and the last one of the same kind */
    int16_t after;
    int16_t kind;
    uint8_t unknown4[8];
};

static_assert(offsetof(SoundControl, kind) == 0x92, "it must match the game");
static_assert(sizeof(SoundControl) == 0x9c, "it must match the game");

} // namespace menu::detail

/* How loud the game plays one of its kinds of sound, such as all helicopters:
 *
 *     SoundVolume helicopters("vehicles_helis");
 *     helicopters.set(0.0F);
 */
class SoundVolume {
  public:
    explicit constexpr SoundVolume(const char *kind) : kind_(ol::textKeyOf(kind)) {}

    /* From 0 to 1. */
    void set(float volume);

    /* As loud as the game wants it again. */
    void reset();

    static constexpr auto needs = ol::listOf<menu::addresses::soundCategories, menu::addresses::soundControlAdd,
                                             menu::addresses::soundControlRemove>;

  private:
    bool add();

    uint32_t kind_;
    menu::detail::SoundControl *control_ = nullptr;
    float applied_ = 1.0F;
    bool hasFailed_ = false;
};
