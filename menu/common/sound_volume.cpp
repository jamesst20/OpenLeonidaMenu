#include "common/sound_volume.hpp"

using namespace ol;

using menu::detail::SoundControl;

namespace {

uintptr_t manager() {
    return memory::readPointer(menu::addresses::soundCategories.get());
}

} // namespace

void SoundVolume::set(float volume) {
    if ((control_ || add()) && volume != applied_) {
        control_->volumeBefore = control_->volume;
        control_->volume = volume;
        control_->target = volume;
        control_->time = 0.0F;
        applied_ = volume;
    }
}

void SoundVolume::reset() {
    auto *const remove = menu::addresses::soundControlRemove.function<void(uintptr_t, SoundControl *)>();
    if (control_ && remove && manager() != 0) {
        remove(manager(), control_);
        control_ = nullptr;
    }
}

/* Tries it only once, because it cannot work later either. */
bool SoundVolume::add() {
    auto *const add = menu::addresses::soundControlAdd.function<SoundControl *(uintptr_t, uint32_t)>();
    if (areKnown(ol::needs<SoundVolume::needs>) && !hasFailed_ && manager() != 0) {
        control_ = add(manager(), kind_);
        hasFailed_ = !control_;
        applied_ = 1.0F;
    }
    return control_;
}
