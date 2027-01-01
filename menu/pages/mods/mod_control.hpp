#pragma once

#include "mods/mod_link.hpp"
#include "mods/mod_settings.hpp"
#include "mods/step_target.hpp"

/* What the player does on the pages of the mods. A setting goes by the ids that its mod has for it and its page. */
class ModControl {
  public:
    constexpr ModLink &link() { return link_; }

    /* As if nothing was done yet. */
    void reset();

    /* Call it after the player switched a mod. */
    void switchMod(const Mod &mod);

    void press(const char *page, const char *id);
    void switchTo(const char *page, const char *id, bool isOn);

    /* The same for a mod that is no script: the value that the setting has now, or that it is pressed. */
    void put(const ModSetting &setting);

    /* For a number that the mod only has a button for. */
    void setNumber(const char *page, const char *id, int32_t wanted);

    /* The number to show: the one that the player wants, until the mod has it. */
    [[nodiscard]] int32_t shownNumber(const ModSetting &setting) const;

    /* Puts the settings to where the player has them. A script does not always publish them again when one of them
     * changes, and what a mod published just before is too old. */
    void keepChoices(ModSettings &settings);

    /* Call it in every frame, with what the mods publish now. Returns true when the rows may show something else now.
     */
    bool update(ModSettings &settings);

  private:
    struct Choice {
        char page[65] = {};
        char id[65] = {};
        float value = 0.0F;
        bool isOfScript = true;
        uint64_t at = 0; /* microseconds */
    };

    [[nodiscard]] const StepTarget *targetOf(const char *page, const char *id) const;
    void choose(const char *page, const char *id, float value, bool isOfScript);
    void forgetRefused();
    void makeRoomForButton(ModSettings &settings);

    ModLink link_;
    FixedList<Choice, 24> choices_; /* the last one at the end */
    bool hasNewChoice_ = false;
    StepTarget targets_[4]; /* for numbers that the player changes one right after the other */

    /* What the player pressed last, as a mod may then wait for a button of the controller. */
    char pressedPage_[65] = {};
    char pressedId_[65] = {};
    uint64_t pressedAt_ = 0; /* microseconds */
};

extern ModControl modControl;
