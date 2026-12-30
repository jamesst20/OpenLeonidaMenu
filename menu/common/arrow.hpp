#pragma once

#include "ol/ol.hpp"

/*
 * Arrows in the world that show whom or what a row is about. The game draws them as a part of the world, so they are
 * behind the menu.
 */

enum class Arrow : uint8_t {
    Chosen, /* in the color that switches have in the theme */
    Other,  /* white, for what is only beside the chosen ones */
};

/* Points at it from above, for one frame. Does nothing when it is gone. */
void showArrow(const ol::Entity &entity, Arrow arrow = Arrow::Chosen);

/* Keeps the arrow of this one above a height in the world, for what is drawn above its head. It stays so until
 * lowerArrows. */
void raiseArrow(const ol::Entity &entity, float height);
void lowerArrows();

inline constexpr auto arrowNeeds = ol::listOf<menu::addresses::markerShow>;
