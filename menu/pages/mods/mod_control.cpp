#include "mods/mod_control.hpp"

using namespace ol;

constinit ModControl modControl;

void ModControl::reset() {
    link_.reset();
    choices_.clear();
    hasNewChoice_ = false;
    pressedAt_ = 0;
    for (StepTarget &target : targets_) {
        target.clear();
    }
}

void ModControl::switchMod(const Mod &mod) {
    link_.sendWishes();
    if (mod.isWanted != mod.isOn) {
        showHelp({mod.isWanted ? "{1} starts the next time you open the game."
                               : "{1} stays off from the next time you open the game.",
                  mod.name});
    }
}

void ModControl::press(const char *page, const char *id) {
    copyText(pressedPage_, page);
    copyText(pressedId_, id);
    pressedAt_ = clockMicroseconds();
    link_.press(page, id);
}

void ModControl::switchTo(const char *page, const char *id, bool isOn) {
    link_.switchTo(page, id, isOn);
    for (int32_t i = choices_.size() - 1; i >= 0; i--) {
        if (sameText(choices_[i].page, page) && sameText(choices_[i].id, id)) {
            choices_.remove(i);
        }
    }
    if (choices_.isFull()) {
        choices_.remove(0);
    }
    Choice choice = {.isOn = isOn, .at = clockMicroseconds()};
    copyText(choice.page, page);
    copyText(choice.id, id);
    choices_.add(choice);
    hasNewChoice_ = true;
}

void ModControl::keepSwitches(ModSettings &settings) {
    constexpr uint64_t knownAfter = 2'000'000; /* microseconds, until the mod has it */
    for (int32_t i = choices_.size() - 1; i >= 0; i--) {
        const Choice &choice = choices_[i];
        ModSetting *const setting = settings.find(choice.page, choice.id);
        if (link_.settingsAt() > choice.at + knownAfter) {
            choices_.remove(i);
        } else if (setting && setting->kind == ModSetting::Kind::Switch) {
            setting->isOn = choice.isOn;
        }
    }
}

const StepTarget *ModControl::targetOf(const char *page, const char *id) const {
    for (const StepTarget &target : targets_) {
        if (target.isFor(page, id)) {
            return &target;
        }
    }
    return nullptr;
}

/* A new one takes a free place. */
void ModControl::setNumber(const char *page, const char *id, int32_t wanted) {
    const StepTarget *const before = targetOf(page, id);
    StepTarget *place = &targets_[0];
    for (StepTarget &target : targets_) {
        if (before ? &target == before : target.isDone()) {
            place = &target;
        }
    }
    place->set(page, id, wanted);
}

int32_t ModControl::shownNumber(const ModSetting &setting) const {
    const StepTarget *const target = targetOf(setting.page, setting.id);
    return target ? target->wanted() : setting.steps.value;
}

bool ModControl::update(ModSettings &settings) {
    link_.update();
    makeRoomForButton(settings);
    bool isOther = hasNewChoice_;
    hasNewChoice_ = false;
    for (StepTarget &target : targets_) {
        isOther = target.update(link_, settings) || isOther;
    }
    return isOther;
}

/* The menu is in the way: it has the buttons, and the game does not see them. */
void ModControl::makeRoomForButton(ModSettings &settings) {
    constexpr uint64_t patience = 3'000'000; /* microseconds */
    if (pressedAt_ == 0) {
        return;
    }
    const ModSetting *const setting = settings.find(pressedPage_, pressedId_);
    if (clockMicroseconds() - pressedAt_ > patience) {
        pressedAt_ = 0;
    } else if (setting && setting->waitsForButton) {
        pressedAt_ = 0;
        closeMenu();
        showHelp("Press the new buttons now, together.");
    }
}
