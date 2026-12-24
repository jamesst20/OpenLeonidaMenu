#pragma once

#include "ol/ol.hpp"

/* A mark on the player's map. The game may remove it, and show() then makes another one. */
class MapMark {
  public:
    void show(const ol::Vec3 &place);
    void hide();

  private:
    uint32_t mark_ = 0; /* the game's number */
};

/* Removes all marks of the menu, also those that an earlier menu left behind. Those still in use come back by
 * themselves. Returns how many there were. */
int32_t removeAllMapMarks();

inline constexpr auto mapMarkNeeds =
    ol::listOf<menu::natives::mapMarkAdd, menu::natives::mapMarkMove, menu::addresses::mapMarkRemove,
               ol::addresses::inventoryLock, ol::addresses::lockEnter, ol::addresses::lockLeave>;
