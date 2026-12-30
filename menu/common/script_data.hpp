#pragma once

#include "ol/ol.hpp"

/* What a script gives to the game's own menus and its HUD, such as whether a mission can be left. It is there for as
 * long as the script wants. */
class ScriptData {
  public:
    /* By the name of its class. Only from the thread of the scripts, as in the frame hook. */
    static ScriptData find(uint32_t name);

    explicit operator bool() const { return values_ != 0; }

    /* Whether this bool is on. False when there is none. */
    [[nodiscard]] bool isOn(uint32_t field) const;

  private:
    uintptr_t fields_ = 0; /* a hash table with where each of them is */
    uintptr_t values_ = 0;
};

inline constexpr auto scriptDataNeeds =
    ol::listOf<menu::addresses::scriptData, menu::addresses::scriptClasses, menu::addresses::scriptObjects,
               ol::addresses::inventoryLock, ol::addresses::lockEnter, ol::addresses::lockLeave>;
