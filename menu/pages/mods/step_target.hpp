#pragma once

#include "mods/mod_link.hpp"
#include "mods/mod_settings.hpp"

/* The number that the player wants, for a setting that a mod only has a button for. The menu presses it as often as
 * that takes, and looks whether it worked. */
class StepTarget {
  public:
    void set(const char *page, const char *id, int32_t wanted);

    /* Call it in every frame, with what the mods publish now. Returns true once it is done, or has given up. */
    bool update(ModLink &link, ModSettings &settings);

    /* The number to show meanwhile. */
    [[nodiscard]] bool isFor(const char *page, const char *id) const;
    [[nodiscard]] int32_t wanted() const { return wanted_; }

    [[nodiscard]] bool isDone() const { return triesLeft_ == 0; }

    void clear() { triesLeft_ = 0; }

  private:
    static constexpr int32_t mostTries = 3;

    char page_[65] = {};
    char id_[65] = {};
    int32_t wanted_ = 0;
    int32_t triesLeft_ = 0; /* 0 while there is nothing to do */
    uint64_t dueAt_ = 0;    /* microseconds */
};
