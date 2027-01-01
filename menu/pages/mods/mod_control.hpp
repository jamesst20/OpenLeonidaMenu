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

    /* For a number that the mod only has a button for. */
    void setNumber(const char *page, const char *id, int32_t wanted);

    /* The number to show: the one that the player wants, until the mod has it. */
    [[nodiscard]] int32_t shownNumber(const ModSetting &setting) const;

    /* Puts the switches to where the player has them. A mod does not always publish its settings again when one of them
     * changes, and what it published just before is too old. */
    void keepSwitches(ModSettings &settings);

    /* Call it in every frame, with what the mods publish now. Returns true when the rows may show something else now.
     */
    bool update(ModSettings &settings);

  private:
    struct Choice {
        char page[65] = {};
        char id[65] = {};
        bool isOn = false;
        uint64_t at = 0; /* microseconds */
    };

    [[nodiscard]] const StepTarget *targetOf(const char *page, const char *id) const;
    void makeRoomForButton(ModSettings &settings);

    ModLink link_;
    FixedList<Choice, 24> choices_; /* of switches, the last one at the end */
    bool hasNewChoice_ = false;
    StepTarget targets_[4]; /* for numbers that the player changes one right after the other */

    /* What the player pressed last, as a mod may then wait for a button of the controller. */
    char pressedPage_[65] = {};
    char pressedId_[65] = {};
    uint64_t pressedAt_ = 0; /* microseconds */
};

extern ModControl modControl;
