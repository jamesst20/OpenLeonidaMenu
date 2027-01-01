#include "mods/step_target.hpp"

using namespace ol;

namespace {

/* Microseconds. The player may still go on, and a mod publishes its new number a moment after a press. */
constexpr uint64_t settlesAfter = 400'000;
constexpr uint64_t publishedAfter = 1'000'000;

} // namespace

void StepTarget::set(const char *page, const char *id, int32_t wanted) {
    const bool isUnderWay = isFor(page, id);
    const uint64_t due = clockMicroseconds() + settlesAfter;
    copyText(page_, page);
    copyText(id_, id);
    wanted_ = wanted;
    triesLeft_ = mostTries;
    dueAt_ = isUnderWay && dueAt_ > due ? dueAt_ : due;
}

bool StepTarget::isFor(const char *page, const char *id) const {
    return triesLeft_ > 0 && sameText(page, page_) && sameText(id, id_);
}

bool StepTarget::update(ModLink &link, ModSettings &settings) {
    if (triesLeft_ == 0) {
        return false;
    }
    const uint64_t now = clockMicroseconds();
    if (!link.isIdle()) {
        dueAt_ = now + publishedAfter;
        return false;
    }
    if (now < dueAt_) {
        return false;
    }
    const ModSetting *const setting = settings.find(page_, id_);
    const int32_t presses =
        setting && setting->kind == ModSetting::Kind::Steps ? setting->steps.pressesTo(wanted_) : -1;
    triesLeft_ = presses > 0 ? triesLeft_ - 1 : 0;
    if (triesLeft_ == 0) {
        return true;
    }
    link.press(page_, id_, presses);
    dueAt_ = now + publishedAfter;
    return false;
}
