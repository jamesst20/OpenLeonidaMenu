#pragma once

#include "ol/ol.hpp"

/* Slow motion, shown on more than one page. */
namespace slowMotion {

extern int32_t choice;
extern const char *const names[];

inline constexpr ol::Item item = ol::Choice("Slow motion", choice, names).needs(ol::needs<menu::natives::timeScale>);

/* Slow motion in this frame only, unless the player chose one. */
void useNow();

/* Call every frame. */
void update();

} // namespace slowMotion
