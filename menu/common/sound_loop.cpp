#include "common/sound_loop.hpp"

using namespace ol;

namespace {

/* With nothing in it, the sound comes from no place in the world. */
struct SoundOptions {
    uint8_t unused[0x50];
};

} // namespace

void SoundLoop::setOn(bool on) {
    if (isOn() && !menu::natives::soundSetHas.call<bool>(set_, name_.sound)) {
        set_ = -1; /* the game dropped both */
        sound_ = -1;
    }
    if (on && !isOn()) {
        start();
    } else if (!on && isOn()) {
        stop();
    }
}

/* The sound belongs to the running script, and is silent without one. */
void SoundLoop::start() {
    const ScriptScope script;
    if (!script || !areKnown(ol::needs<SoundLoop::needs>)) {
        return;
    }
    set_ = menu::natives::soundSetOpen.call<int32_t>(name_.set, 0);
    if (set_ < 0) {
        return;
    }
    const SoundOptions options = {};
    sound_ = menu::natives::soundCreate.call<int32_t>(set_, name_.sound, &options);
    if (isOn()) {
        menu::natives::soundStart.call(sound_, &options);
    } else {
        menu::natives::soundSetClose.call(set_);
        set_ = -1;
    }
}

void SoundLoop::stop() {
    menu::natives::soundStop.call(sound_, 0);
    menu::natives::soundFree.call(sound_);
    menu::natives::soundSetClose.call(set_);
    set_ = -1;
    sound_ = -1;
}
